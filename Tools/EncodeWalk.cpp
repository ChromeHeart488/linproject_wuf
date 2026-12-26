// Encode the game's own numbered frames and mixer WAV using Windows Media Foundation.
// Usage: EncodeWalk.exe <frame directory> <number of frames> <mix.wav or -> <output.mp4>
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <cstdio>
#include <string>
#include <vector>
#include <fstream>
#include <algorithm>
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")
using Microsoft::WRL::ComPtr;
#define OK(expr) do {HRESULT hr=(expr); if(FAILED(hr)){printf("line %d HRESULT %08lx\n",__LINE__,hr);return 1;}} while(0)

int wmain(int argc,wchar_t** argv)
{
    if(argc!=5) return 2;
    const int frames=_wtoi(argv[2]),fps=15;
    if(frames<1) return 2;
    OK(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    OK(MFStartup(MF_VERSION));
    ComPtr<IWICImagingFactory> factory;
    OK(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    ComPtr<IMFSinkWriter> out;
    OK(MFCreateSinkWriterFromURL(argv[4],nullptr,nullptr,&out));
    UINT32 width=0,height=0;
    DWORD video=0,audio=0;
    auto decode=[&](int index,IMFMediaBuffer** buffer)->int {
        wchar_t file[1024];
        swprintf_s(file,L"%s\\%06d.jpg",argv[1],index);
        ComPtr<IWICBitmapDecoder> decoder;
        OK(factory->CreateDecoderFromFilename(file,nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder));
        ComPtr<IWICBitmapFrameDecode> frame;
        OK(decoder->GetFrame(0,&frame));
        UINT w,h;
        OK(frame->GetSize(&w,&h));
        if(!index){width=w;height=h;}
        if(w!=width || h!=height)return 3;
        ComPtr<IWICFormatConverter> convert;
        OK(factory->CreateFormatConverter(&convert));
        OK(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGR,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        DWORD size=w*h*4;
        OK(MFCreateMemoryBuffer(size,buffer));
        BYTE* pixels=nullptr;
        OK((*buffer)->Lock(&pixels,nullptr,nullptr));
        OK(convert->CopyPixels(nullptr,w*4,size,pixels));
        OK((*buffer)->Unlock());
        OK((*buffer)->SetCurrentLength(size));
        return 0;
    };
    ComPtr<IMFMediaBuffer> first;
    if(decode(0,&first))return 3;
    for(int input=0;input<2;++input)
    {
        ComPtr<IMFMediaType> fmt;
        OK(MFCreateMediaType(&fmt));
        OK(fmt->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
        OK(fmt->SetGUID(MF_MT_SUBTYPE,input?MFVideoFormat_RGB32:MFVideoFormat_H264));
        OK(fmt->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive));
        OK(MFSetAttributeSize(fmt.Get(),MF_MT_FRAME_SIZE,width,height));
        OK(MFSetAttributeRatio(fmt.Get(),MF_MT_FRAME_RATE,fps,1));
        OK(MFSetAttributeRatio(fmt.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1));
        if(input) {
            OK(fmt->SetUINT32(MF_MT_DEFAULT_STRIDE,width*4));
            OK(out->SetInputMediaType(video,fmt.Get(),nullptr));
        } else {
            OK(fmt->SetUINT32(MF_MT_AVG_BITRATE,4200000));
            OK(out->AddStream(fmt.Get(),&video));
        }
    }
    std::vector<BYTE> pcm;
    unsigned rate=0,channels=0;
    if(std::wstring(argv[3])!=L"-")
    {
        std::ifstream f(argv[3],std::ios::binary);
        if(!f)return 4;
        f.seekg(12);
        while(f){
            DWORD id=0,sz=0;
            f.read((char*)&id,4);f.read((char*)&sz,4);
            if(!f || sz>200000000)break;
            if(id==0x20746d66 && sz>=16) {
                WAVEFORMATEX fmt={}; f.read((char*)&fmt,16); f.seekg(sz-16,std::ios::cur);
                if(fmt.wBitsPerSample!=16 || fmt.wFormatTag!=1)return 5;
                channels=fmt.nChannels;rate=fmt.nSamplesPerSec;
            } else if(id==0x61746164) {
                pcm.resize(sz);f.read((char*)pcm.data(),sz);break;
            } else f.seekg(sz+(sz%2),std::ios::cur);
        }
        if(!rate || !channels || pcm.empty())return 6;
        printf("mix %u Hz, %u channels, %0.2f seconds\n",rate,channels,double(pcm.size())/2/channels/rate);
        for(int input=0;input<2;++input)
        {
            ComPtr<IMFMediaType> fmt;
            OK(MFCreateMediaType(&fmt));
            OK(fmt->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio));
            OK(fmt->SetGUID(MF_MT_SUBTYPE,input?MFAudioFormat_PCM:MFAudioFormat_AAC));
            OK(fmt->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,channels));
            OK(fmt->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16));
            OK(fmt->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,rate));
            OK(fmt->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,input?rate*channels*2:16000));
            if(input) {
                OK(fmt->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,channels*2));
                OK(out->SetInputMediaType(audio,fmt.Get(),nullptr));
            } else OK(out->AddStream(fmt.Get(),&audio));
        }
    }
    OK(out->BeginWriting());
    for(int i=0;i<frames;++i)
    {
        const LONGLONG t=10000000LL*i/fps,dt=(10000000LL*(i+1)/fps)-t;
        ComPtr<IMFMediaBuffer> rgb;
        if(!i)rgb=first;
        else if(decode(i,&rgb))return 7;
        ComPtr<IMFSample> sample;
        OK(MFCreateSample(&sample));
        OK(sample->AddBuffer(rgb.Get()));
        OK(sample->SetSampleTime(t));
        OK(sample->SetSampleDuration(dt));
        OK(out->WriteSample(video,sample.Get()));
        if(!pcm.empty()){
            const DWORD offset=i*rate/fps*channels*2;
            if(offset>=pcm.size())continue;
            const DWORD size=(std::min)(DWORD(pcm.size())-offset,((i+1)*rate/fps)*channels*2-offset);
            ComPtr<IMFMediaBuffer> bytes;
            OK(MFCreateMemoryBuffer(size,&bytes));
            BYTE* dst=nullptr;
            OK(bytes->Lock(&dst,nullptr,nullptr));
            memcpy(dst,pcm.data()+offset,size);
            OK(bytes->Unlock());OK(bytes->SetCurrentLength(size));
            ComPtr<IMFSample> sound;
            OK(MFCreateSample(&sound));
            OK(sound->AddBuffer(bytes.Get()));OK(sound->SetSampleTime(t));OK(sound->SetSampleDuration(dt));
            OK(out->WriteSample(audio,sound.Get()));
        }
    }
    OK(out->Finalize());
    printf("H.264 %ux%u, %d frames, %.2f seconds\n",width,height,frames,double(frames)/fps);
    return 0;
}
