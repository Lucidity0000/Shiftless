#pragma once
#include "llama.h"
#include "ggml-cpu.h"
#include <windows.h>
#include <algorithm>
#include <memory>

namespace mori::local {
// Both the prefix compiler and the one-shot worker use the pinned Qwen
// weights, FP16 KV format and the same single-output CPU execution path.
inline llama_model* loadModel(const char* path) {
    llama_log_set([](ggml_log_level,const char*,void*){},nullptr);
    llama_backend_init();
    auto m=llama_model_default_params();
    m.n_gpu_layers=0;
    m.use_mmap=true;
    m.use_extra_bufts=false; // Repacking copies mapped matrices to the heap.
    return llama_model_load_from_file(path,m);
}

class Decoder {
    std::unique_ptr<ggml_threadpool,decltype(&ggml_threadpool_free)> pool{nullptr,ggml_threadpool_free};
    std::unique_ptr<llama_context,decltype(&llama_free)> context{nullptr,llama_free};
public:
    Decoder(llama_model* model,int tokens,int capacity) {
        auto params=llama_context_default_params();
        params.n_ctx=capacity;
        params.n_batch=tokens;
        params.n_ubatch=std::min(tokens,64);
        params.flash_attn_type=LLAMA_FLASH_ATTN_TYPE_ENABLED;
        // Prompt matrix products scale further than bandwidth-bound generation.
        const int cores=std::max(1,int(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS))/2);
        params.n_threads_batch=std::min(cores,12);
        params.n_threads=std::min(cores,8);
        context.reset(llama_init_from_model(model,params));
        if (!context) return;
        auto settings=ggml_threadpool_params_default(params.n_threads_batch);
        pool.reset(ggml_threadpool_new(&settings));
        llama_attach_threadpool(context.get(),pool.get(),nullptr);
    }
    llama_context* get() const {return context.get();}
    bool decode(llama_token* ids,int count) {
        // The logical batch requests logits only for the final input token.
        // llama.cpp splits it internally into bounded physical microbatches.
        return llama_decode(get(),llama_batch_get_one(ids,count))==0;
    }
    llama_token greedy(int vocabSize) const {
        // Match llama's first-maximum tie break without materializing an
        // array of 151,936 {id, logit, probability} records for every token.
        auto logits=llama_get_logits_ith(get(),-1);
        if (!logits) return LLAMA_TOKEN_NULL;
        return llama_token(std::max_element(logits,logits+vocabSize)-logits);
    }
};
}
