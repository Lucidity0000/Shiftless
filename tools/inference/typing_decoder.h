#pragma once
#include "typing_vocab.h"
#include <windows.h>
#include <immintrin.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <thread>
#include <type_traits>

// The automatic helper runs one of two pinned Llama decoders. Qwen and
// its instruction-following context stay out of this process.
namespace mori::typing {
constexpr int Width=512, Head=64, Capacity=32, Batch=8, MaxThreads=6;

// Static row partitions avoid queueing thousands of tiny matrix jobs. All
// threads belong to this one short, below-normal-priority request.
class Team {
    int count=1;
    std::array<std::thread,MaxThreads-1> threads;
    std::atomic<unsigned> phase{0};
    std::atomic<int> done{0};
    void (*work)(void*,int,int)=nullptr;
    void* data=nullptr;
    void run(int i) {
        unsigned seen=0;
        for (;;) {
            while (phase.load(std::memory_order_acquire)==seen) _mm_pause();
            ++seen;
            if (!work) return;
            work(data,i,count);
            done.fetch_add(1,std::memory_order_release);
        }
    }
public:
    Team() {
        const int limit=std::min(MaxThreads,int(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)/2));
        while (count<limit) {
            try { threads[count-1]=std::thread(&Team::run,this,count); }
            catch (...) {break;}
            ++count;
        }
    }
    ~Team() {
        work=nullptr;
        phase.fetch_add(1,std::memory_order_release);
        for (int i=0;i<count-1;++i) threads[i].join();
    }
    template<class F> void parallel(F f) {
        work=[](void* fn,int i,int n){(*static_cast<F*>(fn))(i,n);};
        data=&f;
        done.store(0,std::memory_order_relaxed);
        phase.fetch_add(1,std::memory_order_release);
        f(0,count);
        while (done.load(std::memory_order_acquire)!=count-1) _mm_pause();
    }
};

template<int N> using Vector=std::array<float,N>;
using Row=Vector<Width>;

template<int N> struct Input {
    int8_t q[N];
    float scale;
    void set(const Vector<N>& x) {
        static_assert(N%32==0);
        const auto sign=_mm256_set1_ps(-0.f);
        auto peak=_mm256_set1_ps(1.e-10f);
        for (int i=0;i<N;i+=8)
            peak=_mm256_max_ps(peak,_mm256_andnot_ps(sign,_mm256_loadu_ps(x.data()+i)));
        auto half=_mm_max_ps(_mm256_castps256_ps128(peak),_mm256_extractf128_ps(peak,1));
        half=_mm_max_ps(half,_mm_movehl_ps(half,half));
        half=_mm_max_ss(half,_mm_shuffle_ps(half,half,_MM_SHUFFLE(1,1,1,1)));
        scale=_mm_cvtss_f32(half)/127;
        const float inv=1/scale;
        auto convert=[&](int i) {
            return _mm256_cvtps_epi32(_mm256_mul_ps(_mm256_loadu_ps(x.data()+i),_mm256_set1_ps(inv)));
        };
        for (int i=0;i<N;i+=32) {
            auto a=_mm256_packs_epi32(convert(i),convert(i+8));
            auto b=_mm256_packs_epi32(convert(i+16),convert(i+24));
            // Both pack instructions operate independently in each 128-bit lane.
            auto bytes=_mm256_permutevar8x32_epi32(_mm256_packs_epi16(a,b),_mm256_setr_epi32(0,4,1,5,2,6,3,7));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(q+i),bytes);
        }
    }
};

// All matrices reference read-only mapped bytes. Inputs and weights lie in
// [-127,127], so a pair of products fits in the signed maddubs accumulator.
template<int N> struct Matrix {
    const float* scales;
    const int8_t* weights;
    void read(const char*& p,int rows) {
        scales=reinterpret_cast<const float*>(p);
        p+=rows*sizeof(float);
        weights=reinterpret_cast<const int8_t*>(p);
        p+=rows*N;
    }
    float dot(int row,const Input<N>& x) const {
        const int8_t* w=weights+row*N;
        auto sum=_mm256_setzero_si256();
        for (int i=0;i<N;i+=32) {
            auto a=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(w+i));
            auto b=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(x.q+i));
            auto pairs=_mm256_maddubs_epi16(_mm256_abs_epi8(a),_mm256_sign_epi8(b,a));
            sum=_mm256_add_epi32(sum,_mm256_madd_epi16(pairs,_mm256_set1_epi16(1)));
        }
        auto s=_mm_add_epi32(_mm256_castsi256_si128(sum),_mm256_extracti128_si256(sum,1));
        s=_mm_add_epi32(s,_mm_srli_si128(s,8));
        s=_mm_add_epi32(s,_mm_srli_si128(s,4));
        return _mm_cvtsi128_si32(s)*(x.scale*scales[row]);
    }
};

template<class Tokenizer> struct Weights {
    static constexpr bool chinese=!std::is_same_v<Tokenizer,Vocab>;
    static constexpr int Hidden=chinese ? 1408 : 2048, Layers=chinese ? 8 : 12;
    static constexpr int KVWidth=chinese ? 128 : Width, Rows=chinese ? 6400 : 99584;
    struct Layer {
        const float *in,*post;
        Matrix<Width> query,key,value,out,gate,up;
        Matrix<Hidden> down;
    };
    Matrix<Width> embed,head;
    Layer layers[Layers];
    const float* norm;
    Tokenizer vocab;
    bool load(std::string_view file) {
        constexpr size_t matrix=Width+sizeof(float);
        constexpr size_t layer=2*Width*sizeof(float)+2*(Width+KVWidth+Hidden)*matrix+Width*(Hidden+sizeof(float));
        constexpr size_t bytes=8+(chinese ? 1 : 2)*Rows*matrix+Layers*layer+Width*sizeof(float);
        if (file.size()<=bytes || !file.starts_with(chinese ? "MORITZ01" : "MORITP01")) return false;
        auto p=file.data()+8;
        auto scale=[&] {auto x=reinterpret_cast<const float*>(p);p+=Width*sizeof(float);return x;};
        embed.read(p,Rows);
        for (auto& l:layers) {
            l.in=scale();
            l.query.read(p,Width);l.key.read(p,KVWidth);l.value.read(p,KVWidth);l.out.read(p,Width);
            l.post=scale();
            l.gate.read(p,Hidden);l.up.read(p,Hidden);l.down.read(p,Width);
        }
        norm=scale();
        if constexpr (chinese) head=embed;
        else head.read(p,Rows);
        return p==file.data()+bytes && vocab.init(file.substr(bytes));
    }
};

template<class Tokenizer> class Decoder {
    using Model=Weights<Tokenizer>;
    static constexpr int Layers=Model::Layers,Hidden=Model::Hidden,KVWidth=Model::KVWidth;
    struct KV {Vector<KVWidth> k,v;};
    struct Frame {
        Row x,q,attention;
        Vector<Head/2> cosine,sine;
        Input<Width> in;
        Vector<Hidden> ff;
        Input<Hidden> mid;
    };
    const Model& model;
    Team team;
    // Allocate once without zero-filling untouched context slots.
    std::unique_ptr<KV[]> kv;
    int capacity=Capacity;
    std::unique_ptr<Frame[]> batch;
    size_t frames=0;
    Input<Width> output;
    int used=0;
    static void normalize(Input<Width>& out,const Row& x,const float* gain) {
        float sum=0;
        for (float v:x) sum+=v*v;
        const float scale=1.f/std::sqrt(sum/Width+1.e-5f);
        Row tmp;
        for (int i=0;i<Width;++i) tmp[i]=x[i]*scale*gain[i];
        out.set(tmp);
    }
    // The source tensors use split-half rotary coordinates per head.
    static void rotate(auto& x,const Frame& f) {
        for (int i=0;i<Head/2;++i) {
            const float c=f.cosine[i],s=f.sine[i];
            for (int j=i;j<int(x.size());j+=Head) {
                const float a=x[j],b=x[j+Head/2];
                x[j]=a*c-b*s;x[j+Head/2]=a*s+b*c;
            }
        }
    }
    static void attend(Frame& f,KV* cache,int pos) {
        rotate(f.q,f);rotate(cache[pos].k,f);
        for (int h=0;h<Width;h+=Head) {
            const int k=h/Head/(Width/KVWidth)*Head;
            float scores[Capacity],peak=-INFINITY;
            for (int i=0;i<=pos;++i) {
                float sum=0;
                for (int j=0;j<Head;++j) sum+=f.q[h+j]*cache[i].k[k+j];
                scores[i]=sum/8;
                peak=std::max(peak,scores[i]);
            }
            float total=0;
            for (int i=0;i<=pos;++i) total+=(scores[i]=std::exp(scores[i]-peak));
            std::fill_n(f.attention.data()+h,Head,0.f);
            for (int i=0;i<=pos;++i) {
                const float a=scores[i]/total;
                for (int j=0;j<Head;++j) f.attention[h+j]+=a*cache[i].v[k+j];
            }
        }
        f.in.set(f.attention);
    }
    void block(std::span<const int> ids,bool last) {
        const int n=int(ids.size());
        for (int t=0;t<n;++t) {
            const int id=ids[t];
            for (int i=0;i<Width;++i) batch[t].x[i]=model.embed.scales[id]*model.embed.weights[id*Width+i];
            // Query and key heads in every layer use the same angles.
            for (int i=0;i<Head/2;++i) {
                const float angle=(used+t)*std::pow(Model::chinese ? 1000000.f : 10000.f,-2.f*i/Head);
                batch[t].cosine[i]=std::cos(angle);
                batch[t].sine[i]=std::sin(angle);
            }
        }
        for (int layer=0;layer<Layers;++layer) {
            const auto& l=model.layers[layer];
            auto cache=kv.get()+layer*capacity;
            // Nothing consumes earlier hidden states after the final
            // layer. Keep all keys and values for future attention, but
            // project only the last query in the entire prompt.
            const int first=layer==Layers-1 ? n-int(last) : 0;
            for (int t=0;t<n;++t) normalize(batch[t].in,batch[t].x,l.in);
            team.parallel([&](int rank,int size){
                for (int i=Width*rank/size;i<Width*(rank+1)/size;++i) for (int t=first;t<n;++t)
                    batch[t].q[i]=l.query.dot(i,batch[t].in);
                for (int i=KVWidth*rank/size;i<KVWidth*(rank+1)/size;++i) for (int t=0;t<n;++t) {
                    const auto& f=batch[t];
                    cache[used+t].k[i]=l.key.dot(i,f.in);
                    cache[used+t].v[i]=l.value.dot(i,f.in);
                }
            });
            for (int t=0;t<first;++t) rotate(cache[used+t].k,batch[t]);
            if (first==n) continue;
            for (int t=first;t<n;++t) attend(batch[t],cache,used+t);
            team.parallel([&](int rank,int size){
                for (int i=Width*rank/size;i<Width*(rank+1)/size;++i) for (int t=first;t<n;++t)
                    batch[t].x[i]+=l.out.dot(i,batch[t].in);
            });
            for (int t=first;t<n;++t) normalize(batch[t].in,batch[t].x,l.post);
            team.parallel([&](int rank,int size){
                for (int i=Hidden*rank/size;i<Hidden*(rank+1)/size;++i) for (int t=first;t<n;++t) {
                    auto& f=batch[t];
                    const float gate=l.gate.dot(i,f.in);
                    f.ff[i]=l.up.dot(i,f.in)*(gate/(1+std::exp(-gate)));
                }
            });
            for (int t=first;t<n;++t) batch[t].mid.set(batch[t].ff);
            team.parallel([&](int rank,int size){
                for (int i=Width*rank/size;i<Width*(rank+1)/size;++i) for (int t=first;t<n;++t)
                    batch[t].x[i]+=l.down.dot(i,batch[t].mid);
            });
        }
        used+=n;
        if (last) normalize(output,batch[n-1].x,model.norm);
    }
public:
    explicit Decoder(const Model& w):model(w) {}
    // The host knows the token budget once the suffix has been tokenized.
    // Most requests use less than half the maximum attention window.
    bool reserve(int positions) {
        if (used || positions<1 || positions>Capacity) return false;
        capacity=positions;
        return true;
    }
    bool decode(std::span<const int> ids) {
        if (ids.empty() || ids.size()>size_t(capacity-used)) return false;
        for (int id:ids) if (id<0 || id>=Tokenizer::size) return false;
        if (!kv) kv.reset(new KV[capacity*Layers]);
        const auto required=std::min<size_t>(Batch,ids.size());
        if (frames<required) {
            batch.reset(new Frame[required]);
            frames=required;
        }
        while (!ids.empty()) {
            auto chunk=ids.first(std::min<size_t>(Batch,ids.size()));
            block(chunk,chunk.size()==ids.size());
            ids=ids.subspan(chunk.size());
        }
        return true;
    }
    float logit(int id) const {return model.head.dot(id,output);}
    struct Guess {
        int id=-1;
        float score=-INFINITY, mass=0;
        float probability() const {return mass>0 ? 1.f/mass : 0.f;}
        // Online softmax, also used to combine the thread-local partitions.
        void add(int token,float logit,float weight=1) {
            if (logit>score || (logit==score && token<id)) {
                mass=weight+mass*std::exp(score-logit);
                score=logit;
                id=token;
            } else mass+=weight*std::exp(logit-score);
        }
    };
    Guess predict(std::span<const TokenRange> ranges) {
        Guess best[MaxThreads]{};
        team.parallel([&](int rank,int size){
            Guess part;
            for (auto [begin,end]:ranges) {
                const int n=end-begin;
                for (int i=begin+n*rank/size;i<begin+n*(rank+1)/size;++i)
                    part.add(i,logit(i));
            }
            best[rank]=part;
        });
        Guess result;
        for (auto& part:best)
            if (part.id>=0) result.add(part.id,part.score,part.mass);
        return result;
    }
    int next() {
        constexpr TokenRange all[]={{0,Tokenizer::size}};
        return predict(all).id;
    }
};
} // namespace mori::typing
