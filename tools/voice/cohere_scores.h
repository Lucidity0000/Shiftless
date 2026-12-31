#pragma once
// Compiled into the pinned Cohere V2 decoder by setup-voice.ps1.
// Sample the existing output row after argmax without changing its decision.
// The callback is active only for the final single-stream CPU pass.
extern "C" bool shiftlessCollectScores();
extern "C" void shiftlessScore(const char* token,const char* second,float margin);

namespace transcribe::cohere_v2 {
template<class Model>
void shiftlessObserve(Model* model,ggml_tensor* logits,const std::vector<int32_t>& winners) {
    if (!shiftlessCollectScores() || !logits || winners.empty() || logits->type!=GGML_TYPE_F32 ||
        logits->ne[0]!=model->hparams.vocab_size || logits->ne[1]!=int64_t(winners.size())) return;
    const int32_t best=winners.back();
    const auto n=model->hparams.vocab_size;
    if (best<0 || best>=n || best==model->hparams.eos_id || n<2) return;
    std::vector<float> row(n);
    ggml_backend_tensor_get(logits,row.data(),(winners.size()-1)*logits->nb[1],row.size()*sizeof(float));
    int32_t next=best ? 0 : 1;
    for (int32_t i=0;i<n;++i) if (i!=best && row[i]>row[next]) next=i;
    const auto margin=row[best]-row[next];
    const auto winner=model->text.decode(&best,1);
    const auto alt=margin<1.75f ? model->text.decode(&next,1) : std::string{};
    shiftlessScore(winner.c_str(),alt.c_str(),margin);
}
}
