#include "DobroiPost.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"
#include "Misc/FileHelper.h"
#include "TimerManager.h"

namespace
{
    constexpr int32 Rate=32000;
    constexpr int32 BoxWaveHeader=44;
}

void ADobroiPost::SetupSound()
{
    if (!FFileHelper::LoadFileToArray(MusicBytes,*(FPaths::ProjectContentDir()/TEXT("G1Audio/A-Box.wav"))) ||
        MusicBytes.Num()!=BoxWaveHeader+Rate*2*6 || FMemory::Memcmp(MusicBytes.GetData(),"RIFF",4)!=0)
    {
        MusicBytes.Reset();
        UE_LOG(LogTemp,Error,TEXT("G1 missing A-Box WAV"));
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("G1 A-Box 6s mono 32000 ready"));
}

UAudioComponent* ADobroiPost::PlayPCM(const uint8* Bytes,int32 Count,float Gain,FVector At) const
{
    if (!GetWorld()->AllowAudioPlayback() || !Bytes || Count<=0) return nullptr;
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels=1;
    Wave->Duration=float(Count)/(2*Rate);
    Wave->QueueAudio(Bytes,Count);
    auto* Voice=NewObject<UAudioComponent>(const_cast<ADobroiPost*>(this));
    Voice->bAutoActivate=false;
    Voice->bAutoDestroy=true;
    Voice->SetSound(Wave);
    Voice->SetVolumeMultiplier(Gain);
    FSoundAttenuationSettings Falloff;
    Falloff.bSpatialize=true;
    Falloff.bAttenuate=true;
    Falloff.AttenuationShapeExtents=FVector(220,0,0);
    Falloff.FalloffDistance=1500;
    Voice->SetAttenuationOverrides(Falloff);
    Voice->SetWorldLocation(At);
    Voice->RegisterComponent();
    Voice->Play();
    // Retire procedural sources even on devices which pad an empty queue with silence.
    FTimerHandle Timer;
    GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(Voice,[Voice](){ Voice->Stop(); }),
        Wave->Duration+.055f,false);
    return Voice;
}

void ADobroiPost::Effect(const FName Kind,FVector At,float Gain) const
{
    if (!GetWorld()->AllowAudioPlayback()) return;
    const bool Wood=Kind=="Wood" || Kind=="Answer";
    const bool Hinge=Kind=="Open" || Kind=="Chair";
    const bool Lock=Kind=="Latch" || Kind=="Relay";
    const float Duration=Wood ? .33f : Hinge ? .64f : Lock ? .23f : .096f;
    const float Freq=Kind=="Answer" ? 214 : Wood ? 166 : Kind=="Chair" ? 288 : Hinge ? 196 :
        Kind=="Click" ? 1710 : Lock ? 540 : Kind=="Selector" ? 850 : 1180;
    FRandomStream Rand(176+int(Freq));
    TArray<int16> PCM;
    PCM.Reserve(int(Rate*Duration));
    float Phase=0,Low=0;
    for (int I=0; I<int(Rate*Duration); ++I)
    {
        const float T=I/float(Rate), U=T/Duration;
        const float Noise=Rand.FRandRange(-1,1);
        Low+=.17f*(Noise-Low);
        Phase+=2*UE_PI*Freq/Rate*(Hinge ? 1+.28f*U+.042f*FMath::Sin(49*T) : 1);
        const float Hit=FMath::Exp(-(Wood ? 13.f : 22.f)*U);
        const float Echo=Lock && T>.074f ? .62f*FMath::Exp(-62*(T-.074f)) : 0;
        float Sample=(Hit+Echo)*(.48f*FMath::Sin(Phase)+.19f*FMath::Sin(Phase*2.41f)+
            (Wood ? .66f*Low : .36f*Noise))+.14f*FMath::Exp(-6*U)*FMath::Sin(Phase*1.51f);
        if (Hinge) Sample+=.35f*FMath::Sin(UE_PI*U)*(Low+.44f*FMath::Sin(Phase)+.21f*FMath::Sin(Phase*3));
        PCM.Add(int16(FMath::Clamp(Sample*27000,-32000.f,32000.f)));
    }
    PlayPCM(reinterpret_cast<uint8*>(PCM.GetData()),PCM.Num()*2,Gain,At);
}

void ADobroiPost::ArchiveSound(float Age,bool bPlaying)
{
    if (IsValid(Music) && (!bPlaying || Age>=16))
    {
        Music->Stop();
        Music=nullptr;
    }
    if (bPlaying && LastArchiveAge>=0 && Age>=LastArchiveAge)
    {
        if (Age<16 && int(Age/6)!=int(LastArchiveAge/6) && MusicBytes.Num())
        {
            const int Start=int(FMath::Fmod(Age,6.f)*Rate)*2;
            const int Size=FMath::Min(MusicBytes.Num()-BoxWaveHeader-Start,int((16-Age)*Rate)*2);
            Music=PlayPCM(MusicBytes.GetData()+BoxWaveHeader+Start,Size,.76f,FVector(3550,3015,290));
        }
        for (float Beat : {16.f,18.f,20.f}) if (LastArchiveAge<Beat && Age>=Beat)
        {
            ++BeatCount;
            Effect("Wood",Post06::Threshold);
            UE_LOG(LogTemp,Display,TEXT("G1 KS-04 knock %.1f"),Beat);
        }
        if (!State.bReplied && LastArchiveAge<32 && Age>=32) Effect("Click",Post06::Threshold,.4f);
    }
    else if (bPlaying && Age<16 && MusicBytes.Num())
    {
        const int Start=int(FMath::Fmod(Age,6.f)*Rate)*2;
        Music=PlayPCM(MusicBytes.GetData()+BoxWaveHeader+Start,FMath::Min(MusicBytes.Num()-BoxWaveHeader-Start,int((16-Age)*Rate)*2),
            .76f,FVector(3550,3015,290));
        BeatCount=0;
        UE_LOG(LogTemp,Display,TEXT("G1 KS-04 music voice=%d"),IsValid(Music));
    }
    const float SinceOpen=Now()-OpenAt;
    if (State.bOpen && SinceOpen>=.85f && SinceOpen<4 && !bChair)
    {
        Effect("Chair",{3250,2200,95},.5f);
        bChair=true;
    }
    if (!State.bOpen) bChair=false;
}
