#pragma once
#include <atomic>
// Sample Grabber is installed with DirectShow on Windows. Pass through unknown
// sample formats and any stream for which an in-place connection is unavailable.
struct __declspec(uuid("0579154A-2B53-4994-B0D0-E773148EFF85")) SampleCB: IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SampleCBMethod(double,IMediaSample*)=0;
    virtual HRESULT STDMETHODCALLTYPE BufferCB(double,BYTE*,long)=0;
};
struct __declspec(uuid("6B652FFF-11FE-4FCE-92AD-0266B5D7C78F")) Grabber: IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetOneShot(BOOL)=0;
    virtual HRESULT STDMETHODCALLTYPE SetMediaType(const AM_MEDIA_TYPE*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetConnectedMediaType(AM_MEDIA_TYPE*)=0;
    virtual HRESULT STDMETHODCALLTYPE SetBufferSamples(BOOL)=0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentBuffer(long*,long*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentSample(IMediaSample**)=0;
    virtual HRESULT STDMETHODCALLTYPE SetCallback(SampleCB*,long)=0;
};
struct Tone:SampleCB {
    std::atomic<int> mode{0};
    std::atomic<bool> ready{false};
    int channels=0,bits=0;
    bool floating=false;
    double lo=0,hi=0,low[32]{},mid[32]{};
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void**pp)override{
        if(!pp)return E_POINTER;*pp=nullptr;
        if(id!=IID_IUnknown&&id!=__uuidof(SampleCB))return E_NOINTERFACE;
        *pp=static_cast<SampleCB*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    void format(const AM_MEDIA_TYPE& t){
        ready=false;
        if(t.formattype!=FORMAT_WaveFormatEx||t.cbFormat<sizeof(WAVEFORMATEX)||!t.pbFormat)return;
        auto f=(const WAVEFORMATEX*)t.pbFormat;
        channels=f->nChannels;bits=f->wBitsPerSample;
        floating=t.subtype==MEDIASUBTYPE_IEEE_FLOAT;
        if((!floating&&t.subtype!=MEDIASUBTYPE_PCM)||channels<1||channels>32||!f->nSamplesPerSec||
          (floating?bits!=32:(bits!=16&&bits!=24&&bits!=32))||f->nBlockAlign!=channels*(bits/8))return;
        lo=1-exp(-6.2831853*180/f->nSamplesPerSec);
        hi=1-exp(-6.2831853*3600/f->nSamplesPerSec);
        fill_n(low,32,0.);fill_n(mid,32,0.);ready=true;
    }
    HRESULT STDMETHODCALLTYPE BufferCB(double,BYTE*,long)override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE SampleCBMethod(double,IMediaSample* s)override{
        AM_MEDIA_TYPE* mt=nullptr;
        if(s->GetMediaType(&mt)==S_OK&&mt){format(*mt);freeType(mt);}
        int m=mode.load();if(!ready||m<=0||m>3)return S_OK;
        BYTE* p=nullptr;if(FAILED(s->GetPointer(&p))||!p)return S_OK;
        int bytes=bits/8,n=s->GetActualDataLength()/bytes;
        static const double gain[][3]={{1,1,1},{1.42,0.85,0.86},{0.62,1.26,0.78},{0.9,0.88,1.35}};
        for(int i=0;i<n;i++,p+=bytes){
            int ch=i%channels;double x;
            if(floating){float a;memcpy(&a,p,4);x=a;}
            else {int a=0;memcpy((BYTE*)&a+4-bytes,p,bytes);x=a/2147483648.;}
            if(!isfinite(x))x=0;
            low[ch]+=lo*(x-low[ch]);mid[ch]+=hi*(x-mid[ch]);
            double y=clamp(low[ch]*gain[m][0]+(mid[ch]-low[ch])*gain[m][1]+(x-mid[ch])*gain[m][2],-1.,1.);
            if(floating){float a=float(y);memcpy(p,&a,4);}
            else {int a=int(y*2147483647.);memcpy(p,(BYTE*)&a+4-bytes,bytes);}
        }return S_OK;
    }
};
static Tone tone;
static Filter insertTone(IGraphBuilder* graph,Pin& out){
    CLSID id;CLSIDFromString(L"{C1F400A0-3F08-11D3-9F0B-006008039E37}",&id);
    Filter fx;ComPtr<Grabber> tap;
    if(!out||FAILED(CoCreateInstance(id,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&fx)))||FAILED(fx.As(&tap)))return {};
    if(FAILED(graph->AddFilter(fx.Get(),L"PlayerQV EQ")))return {};
    auto i=pin(fx.Get(),PINDIR_INPUT),o=pin(fx.Get(),PINDIR_OUTPUT);
    AM_MEDIA_TYPE t{};
    if(i&&o&&SUCCEEDED(graph->ConnectDirect(out.Get(),i.Get(),nullptr))&&SUCCEEDED(tap->GetConnectedMediaType(&t))){
        tone.format(t);
        CoTaskMemFree(t.pbFormat);if(t.pUnk)t.pUnk->Release();
        if(tone.ready&&SUCCEEDED(tap->SetCallback(&tone,0))){out=o;return fx;}
    }
    tone.ready=false;
    graph->RemoveFilter(fx.Get());return {};
}
