"""Train and export the Shiftless 2-head compact encoder. Requires Python 3 + NumPy.

A learned query token conditions the model on the task and optional completion
prefix. Only its output is used, so unused rows of Q, the output projection and
the FFN can be elided exactly in a single encoder block. Padding is masked.
"""
import os
from pathlib import Path
import json
import zlib
os.environ["OPENBLAS_NUM_THREADS"] = os.environ["MKL_NUM_THREADS"] = "1"
import numpy as np
from model_data import RANK, COMPLETE

rng = np.random.default_rng(592011)
width, heads, slots, hidden = 32, 2, 9, 48
head = width // heads
anchors = list(dict.fromkeys(a for a, _, _ in COMPLETE))
rank_task = 1
words = sorted({word for _, cues in RANK for word in cues.split()})
index = {w: 2 + len(anchors) + i for i, w in enumerate(words)}
groups = [[index[w] for w in sorted(set(cues.split()))] for _, cues in RANK]
cue_map = {aliases.split()[0]: i for i, (aliases, _) in enumerate(RANK)}
assert sum(map(len, groups)) == len(words)
vocab = len(index) + len(anchors) + 2
classes = len(RANK) + len(COMPLETE)


def examples():
    """Generate token sequences with earlier, less relevant context terms."""
    xs, ys = [], []

    def add(task, signal, label, repeats):
        for _ in range(repeats):
            count = int(rng.choice([0, 1, 2, 3, 4, 5, 6, 7], p=[.33, .2, .15, .1, .07, .06, .05, .04]))
            noise = rng.integers(2 + len(anchors), vocab, size=count).tolist()
            row = [task] + signal + noise
            xs.append(row + [0] * (slots-len(row)))
            ys.append(label)

    for cls, group in enumerate(groups):
        for cue in group:
            add(rank_task, [cue], cls, 36)
    for i, (prefix, _, topic) in enumerate(COMPLETE):
        task = 2 + anchors.index(prefix)
        if not topic:
            blocked = {x for a, _, t in COMPLETE if a == prefix and t for x in groups[cue_map[t]]}
            for _ in range(130):
                if rng.random() < 0.4:
                    add(task, [], len(RANK)+i, 1)
                else:
                    word = int(rng.integers(2 + len(anchors), vocab))
                    if word not in blocked:
                        add(task, [word], len(RANK)+i, 1)
            # Exclude accidentally generated contexts with a relevant cue.
            for j in range(len(xs) - 1, -1, -1):
                if ys[j] != len(RANK) + i:
                    break
                if xs[j][1] in blocked:
                    xs[j][1:] = [0] * (slots-1)
        else:
            for cue in groups[cue_map[topic]]:
                add(task, [cue], len(RANK)+i, 18)
    return np.asarray(xs, dtype=np.int32), np.asarray(ys, dtype=np.int32)


def softmax(x):
    v = np.exp(x - np.max(x, axis=-1, keepdims=True))
    return v / np.sum(v, axis=-1, keepdims=True)


def norm(x):
    y = x - np.mean(x, axis=-1, keepdims=True)
    inv = (np.mean(y*y, axis=-1, keepdims=True) + 1e-5) ** -0.5
    return y*inv, inv


def norm_grad(y, inv, grad):
    d = grad - np.mean(grad, axis=-1, keepdims=True)
    return inv * (d - y * np.mean(y*d, axis=-1, keepdims=True))


def step(x, y, p, gradients=True):
    b = x.shape[0]
    e = p["tokens"][x] + p["positions"]
    q = (e[:, 0] @ p["query"]).reshape(b, heads, head)
    k = (e @ p["keys"]).reshape(b, slots, heads, head)
    v = (e @ p["values"]).reshape(b, slots, heads, head)
    scores = np.einsum("bhd,bthd->bht", q, k) / np.float32(head**0.5)
    a = softmax(np.where(x[:, None, :] == 0, np.float32(-1e4), scores))
    pool = np.einsum("bht,bthd->bhd", a, v).reshape(b, width)
    z, inv = norm(e[:, 0] + pool @ p["project"])
    ff = np.maximum(z @ p["up"], 0)
    h, inv2 = norm(z + ff @ p["down"])
    logits = h @ p["classifier"]
    prob = softmax(logits)
    correct = np.argmax(prob, axis=-1) == y
    if not gradients:
        return correct, prob[np.arange(b), y]
    prob[np.arange(b), y] -= 1
    prob /= b
    g = {}
    g["classifier"] = h.T @ prob
    dh = norm_grad(h, inv2, prob @ p["classifier"].T)
    g["down"] = ff.T @ dh
    df = (dh @ p["down"].T) * (ff > 0)
    g["up"] = z.T @ df
    dz = norm_grad(z, inv, dh + df @ p["up"].T)
    g["project"] = pool.T @ dz
    dp = (dz @ p["project"].T).reshape(b, heads, head)
    da = np.einsum("bhd,bthd->bht", dp, v)
    ds = a * (da - (a * da).sum(axis=-1, keepdims=True)) / np.float32(head**0.5)
    dq = np.einsum("bht,bthd->bhd", ds, k).reshape(b, width)
    dk = np.einsum("bht,bhd->bthd", ds, q).reshape(b*slots, width)
    dv = np.einsum("bht,bhd->bthd", a, dp).reshape(b*slots, width)
    g["query"] = e[:, 0].T @ dq
    g["keys"] = e.reshape(b*slots, width).T @ dk
    g["values"] = e.reshape(b*slots, width).T @ dv
    de = (dk @ p["keys"].T + dv @ p["values"].T).reshape(b, slots, width)
    de[:, 0] += dz + dq @ p["query"].T
    g["positions"] = de.sum(axis=0)
    dt = np.zeros_like(p["tokens"])
    np.add.at(dt, x.ravel(), de.reshape(-1, width))
    g["tokens"] = dt
    return correct, g


def optimize():
    params = {}
    shapes = {
        "tokens": (vocab, width), "positions": (slots, width),
        "query": (width, width), "keys": (width, width), "values": (width, width),
        "project": (width, width), "up": (width, hidden), "down": (hidden, width),
        "classifier": (width, classes),
    }
    for k, shape in shapes.items():
        std = .12 if k == "tokens" else .025 if k == "positions" else .75 / shape[0]**.5
        params[k] = rng.normal(0, std, size=shape).astype(np.float32)
    m = {k: np.zeros_like(v) for k, v in params.items()}
    v = {k: np.zeros_like(v) for k, v in params.items()}
    t = 0
    for epoch in range(18):
        xs, ys = examples()
        order = rng.permutation(len(xs))
        total = 0
        for start in range(0, len(xs), 128):
            idx = order[start:start+128]
            hits, grad = step(xs[idx], ys[idx], params)
            total += hits.sum()
            t += 1
            lr = (.007 if epoch < 11 else .002 if epoch < 16 else .0006)
            for k, g in grad.items():
                m[k] = .9 * m[k] + .1 * g
                v[k] = .999 * v[k] + .001 * g*g
                params[k] -= lr * (m[k] / (1-.9**t)) / (np.sqrt(v[k] / (1-.999**t)) + 1e-8)
        print(f"Epoch {epoch+1}, {len(xs)} synthetic examples, accuracy {total / len(xs):.4f}",flush=True)
    return params


def cpp(s):
    return 'L' + json.dumps(s, ensure_ascii=False)


def export(params):
    lines = ["// Generated by tools/train_model.py using tools/model_data.py.",
             "// Quantized signed INT8 weights with independent scales per output.",
             "#pragma once", '#include "model.h"', "namespace mori::model::weights {",
             f"inline constexpr int width={width}, heads={heads}, hidden={hidden}, classes={classes};",
             f"static_assert(slots=={slots});",
             "struct Cues { View token; uint16_t id; };", "inline constexpr Cues words[] = {"]
    for word, i in index.items():
        lines.append(f"    {{{cpp(word)},{i}}},")
    lines += ["};", "struct Surface { View value; uint16_t label; };", "inline constexpr Surface candidates[] = {"]
    for label, (aliases, _) in enumerate(RANK):
        for alias in aliases.split():
            lines.append(f"    {{{cpp(alias)},{label}}},")
    lines += ["};", "struct Ending { View prefix, suffix; uint16_t task,label; };", "inline constexpr Ending endings[] = {"]
    for i, (prefix, suffix, _) in enumerate(COMPLETE):
        lines.append(f"    {{{cpp(prefix)},{cpp(suffix)},{2+anchors.index(prefix)},{len(RANK)+i}}},")
    lines += ["};", f"inline constexpr int vocab={vocab}, tasks={2+len(anchors)}, topics={len(RANK)};"]
    nbytes = 0
    dequant = {}
    for name, weight in params.items():
        transposed = name not in ("tokens", "positions")
        w = weight.T if transposed else weight
        scale = np.maximum(np.max(np.abs(w), axis=1), 1e-8)/127
        q = np.rint(w / scale[:, None]).astype(np.int8)
        nbytes += q.nbytes + scale.nbytes
        restored = q.astype(np.float32) * scale[:, None]
        dequant[name] = restored.T if transposed else restored
        rows, cols = q.shape
        lines.append(f"inline constexpr Matrix<{rows},{cols}> {name} = {{{{")
        for s, values in zip(scale, q):
            lines.append("    {" + f"{s:.9e}f," + "{" + ",".join(map(str,values.tolist())) + "}},")
        lines.append("}};")
    # Protocol compatibility stamp, never used as an authentication mechanism.
    stamp = zlib.crc32("\n".join(lines).encode("utf-8"))
    lines.append(f"inline constexpr uint32_t revision=0x{stamp:08x}u;")
    lines.append("} // namespace mori::model::weights\n")
    path = Path(__file__).resolve().parents[1] / "src" / "model_weights.h"
    path.write_text("\n".join(lines),encoding="utf8", newline="\n")
    x, y = examples()
    print(f"{nbytes} bytes of quantized parameters including row scales")
    for kind, mask in [("rank",x[:,0] == 1), ("completion",x[:,0] != 1)]:
        hits, conf = step(x[mask], y[mask], dequant, gradients=False)
        print(f"{kind}, resampled validation {hits.sum()}/{len(hits)}, confidence p05 {np.quantile(conf,.05):.3f}")


if __name__ == "__main__":
    export(optimize())
