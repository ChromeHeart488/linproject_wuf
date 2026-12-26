// Inspect the encoded tracks and sample count without touching any capture devices.
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <cstdio>
#include <vector>
#include <algorithm>
#pragma comment(lib,"mfplat.lib")
#pragma comment(lib,"mfreadwrite.lib")
#pragma comment(lib,"mfuuid.lib")
#pragma comment(lib,"ole32.lib")
using Microsoft::WRL::ComPtr;
#define OK(cmd) do {HRESULT hr=(cmd);if(FAILED(hr)){printf("%d: %08lx\n",__LINE__,hr);return 1;}}while(0)
int wmain(int argc,wchar_t** argv)
{
    if(argc!=4)return 1;
    OK(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
    OK(MFStartup(MF_VERSION));
    ComPtr<IMFSourceReader> reader;
    ComPtr<IMFAttributes> settings;
    OK(MFCreateAttributes(&settings,1));
    OK(settings->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE));
    OK(MFCreateSourceReaderFromURL(argv[1],settings.Get(),&reader));
    DWORD track=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    ComPtr<IMFMediaType> fmt;
    OK(reader->GetNativeMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,0,&fmt));
    GUID audio;
    OK(fmt->GetGUID(MF_MT_SUBTYPE,&audio));
    if(audio!=MFAudioFormat_AAC)return 2;
    fmt.Reset();OK(MFCreateMediaType(&fmt));
    OK(fmt->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
    OK(fmt->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32));
    OK(reader->SetCurrentMediaType(track,nullptr,fmt.Get()));
    fmt.Reset();OK(reader->GetCurrentMediaType(track,&fmt));
    UINT32 w=0,h=0;
    OK(MFGetAttributeSize(fmt.Get(),MF_MT_FRAME_SIZE,&w,&h));
    int count=0;
    for(;;){
        ComPtr<IMFSample> sample;
        DWORD flags=0;LONGLONG ts=0;
        OK(reader->ReadSample(track,0,nullptr,&flags,&ts,&sample));
        if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;
        if(!sample)continue;
        if(++count!=_wtoi(argv[2]))continue;
        ComPtr<IMFMediaBuffer> buffer;OK(sample->ConvertToContiguousBuffer(&buffer));
        ComPtr<IMF2DBuffer> plane;
        BYTE* data=nullptr;LONG pitch=0;
        if(SUCCEEDED(buffer.As(&plane))) {OK(plane->Lock2D(&data,&pitch));}
        else {
            OK(buffer->Lock(&data,nullptr,nullptr));
            pitch=(LONG)MFGetAttributeUINT32(fmt.Get(),MF_MT_DEFAULT_STRIDE,-(int)w*4);
            if(pitch<0)data-=pitch*(h-1);
        }
        FILE* file=nullptr;_wfopen_s(&file,argv[3],L"wb");if(!file)return 3;
        BITMAPFILEHEADER bh={};BITMAPINFOHEADER ih={};
        bh.bfType=0x4D42;bh.bfOffBits=sizeof(bh)+sizeof(ih);bh.bfSize=bh.bfOffBits+w*h*4;
        ih.biSize=sizeof(ih);ih.biWidth=w;ih.biHeight=-(LONG)h;ih.biPlanes=1;ih.biBitCount=32;
        fwrite(&bh,1,sizeof(bh),file);fwrite(&ih,1,sizeof(ih),file);
        for(LONG y=0;y<(LONG)h;++y)fwrite(data+pitch*y,1,w*4,file);
        fclose(file);
        if(plane)plane->Unlock2D();else buffer->Unlock();
        printf("Frame %d %ux%u pitch=%ld at %.2f s\n",count,w,h,pitch,ts/10000000.);
    }
    printf("Decoded %d frames and verified AAC track\n",count);
    return count>0 ? 0:1;
}
