#include "BDR90.h"
#include "DobroiPlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

USceneComponent* ABDR90::Joint(USceneComponent* Parent,FVector At)
{
    auto* C=NewObject<USceneComponent>(this);
    C->SetupAttachment(Parent);
    C->SetRelativeLocation(At);
    C->RegisterComponent();
    return C;
}

UStaticMeshComponent* ABDR90::Part(USceneComponent* Parent,int32 Form,FVector At,FVector Size,uint32 Color,
    FRotator Rotation,float Glow,bool Solid)
{
    auto* M=NewObject<UStaticMeshComponent>(this,*FString::Printf(TEXT("Range_%04d"),PartIndex++));
    if (Solid) M->SetNetAddressable();
    M->SetupAttachment(Parent);
    M->SetStaticMesh(Shapes[Form]);
    M->SetRelativeLocationAndRotation(At,Rotation);
    M->SetRelativeScale3D(Size/100.);
    M->SetCanEverAffectNavigation(false);
    M->SetCollisionEnabled(Solid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    M->SetCollisionResponseToAllChannels(ECR_Block);
    M->SetCastShadow(Solid);
    if (Base)
    {
        auto& Mat=Finishes.FindOrAdd((uint64(Color)<<32)|uint32(Glow*1000));
        if (!Mat)
        {
            Mat=UMaterialInstanceDynamic::Create(Base,this);
            const auto Tint=FLinearColor::FromSRGBColor(FColor(Color|0xff000000));
            Mat->SetVectorParameterValue("Paint",Tint);
            Mat->SetVectorParameterValue("Glow",Tint*Glow);
        }
        M->SetMaterial(0,Mat);
    }
    M->RegisterComponent();
    return M;
}

void ABDR90::BuildGun()
{
    Frame=Joint(RootComponent,{0,0,0});
    Pivot=Joint(Frame,{7,0,-2.2});
    const uint32 Steel=0x344454, Edge=0x85909a, Black=0x111b24, Bronze=0xc88742, Gold=0xffc365;
    const uint32 Oak=0x84381d, Walnut=0x532214, Carve=0x361712;
    const FRotator Axial(90,0,0);
    // The receiver stays on the stock while the two chambers turn about the underside pin.
    Part(Frame,2,{-27,0,-4},{33,5.8,13.5},Oak,{7,0,0});
    Part(Frame,2,{-15,0,-2.6},{20,5.2,6.7},Walnut,{11,0,0});
    Part(Frame,2,{-13,0,-5.3},{6.5,4.9,11},Oak,{25,0,0});
    Part(Frame,0,{-41,0,-6},{2.5,5.3,11.4},Carve,{-5,0,0});
    Part(Frame,0,{-42.5,0,-6},{.8,5.5,11.8},Black,{-5,0,0});
    Part(Frame,2,{-5.4,0,-1.2},{14,6.3,6.8},Steel);
    Part(Frame,0,{-2.2,0,-.8},{4.5,6.1,5.3},Steel);
    Part(Frame,2,{1.5,0,-3},{15.4,6.4,3.5},Steel);
    Part(Frame,0,{-.18,0,-.6},{.5,6.6,5.4},Black);
    Part(Frame,0,{-1.3,0,1.93},{2.4,5.9,.27},Edge);
    Part(Frame,2,{-7,0,1.76},{8.6,2.2,1.08},Black);
    Part(Frame,1,{-4.2,0,2.2},{1.9,1.9,.6},Bronze);
    Part(Frame,1,{-4.2,0,2.55},{.78,.78,.16},Black);
    Part(Frame,2,{-6.8,0,2.52},{6.1,1.24,.6},Edge,{0,-9,0});
    Part(Frame,0,{-5,0,-8},{8,.63,.52},Black);
    for (int I=0;I<2;++I)
    {
        const int S=I ? 1 : -1;
        const double Y=S*1.59;
        Part(Frame,0,{-5.+S*4,0,-6},{.65,.66,4.65},Black,{-S*18.,0,0});
        Part(Frame,2,{-4.8+S*1.4,0,-5.3},{.68,.72,3.5},Bronze,{-16,0,0});
        Part(Frame,1,{7,S*3.14,-2.22},{2.4,2.4,.36},Bronze,{0,0,90});
        Part(Frame,1,{7,S*3.35,-2.22},{1.54,1.54,.18},Black,{0,0,90});
        Part(Frame,2,{-3,S*2.98,-1.38},{10,.56,3.9},Bronze);
        Part(Frame,2,{-3,S*3.1,-1.38},{8.9,.48,3.2},Steel);
        for (int K=-2;K<=2;K++)
            Part(Frame,0,{-3.+K*1.18,S*3.35,-1.4},{.72,.12,.72},Gold,{45,0,0});
        Part(Frame,0,{-5.4,S*1.8,1.45},{5,.18,.27},Gold, {5,0,0});
        Sight[I]=Part(Frame,2,{-2.5,Y,2.15},{1.5,.56,.42},Gold,FRotator::ZeroRotator,1.3f);
        Part(Pivot,1,{25,Y,2.2},{2.82,2.82,64},Steel,Axial);
        Part(Pivot,1,{.7,Y,2.2},{3.15,3.15,15.5},Black,Axial);
        Part(Pivot,1,{-.2,Y,2.2},{3.21,3.21,12},Steel,Axial);
        for (double X:{-6.9,6.2,7.2,53.4,56.5})
            Part(Pivot,1,{X,Y,2.2},{3.24,3.24,.34},X==6.2 ? Bronze : Edge,Axial);
        Part(Pivot,1,{57.05,Y,2.2},{2.24,2.24,.14},0x030506,Axial);
        Part(Pivot,1,{-7.13,Y,2.2},{2.66,2.66,.12},0x030506,Axial);
        Part(Pivot,0,{25,Y,3.615},{63,.13,.08},Edge);
        for (int K=0;K<2;++K)
        {
            Shell[I][K]=Part(Pivot,1,{-7.3,Y,2.2},{2.35,2.35,.27},K ? 0x3293b1 : 0xcd3b23,Axial,.5);
            auto* Cap=Joint(Pivot,{-7.5,Y,2.2});
            Cap->AttachToComponent(Shell[I][K],FAttachmentTransformRules::KeepWorldTransform);
            Part(Cap,1,{0,0,0},{1.68,1.68,.17},Gold,Axial,.35f);
            Part(Cap,1,{-.12,0,0},{.82,.82,.16},Bronze,Axial);
            Part(Cap,1,{-.23,0,0},{.62,.62,.16},Edge,Axial);
        }
    }
    Part(Pivot,0,{25,0,3.55},{64,.94,.48},Black);
    Part(Pivot,0,{25,0,3.82},{64,.27,.08},Bronze);
    Part(Pivot,2,{55,0,4.23},{.91,.84,.88},0xff9029,{},2.4f);
    Part(Pivot,2,{16,0,-.12},{32,6.52,4.75},Oak);
    Part(Pivot,2,{16,0,-1.7},{27,5.1,2.3},Walnut);
    for (int I=0;I<15;++I)
        Part(Pivot,2,{10.+I,0,-.73},{.44,6.57,3.46},I%3 ? Carve : Walnut,{-18,0,0});
    Flash=NewObject<UPointLightComponent>(this);
    Flash->SetupAttachment(RootComponent);
    Flash->SetLightColor(FLinearColor(1,.51f,.12f));
    Flash->SetAttenuationRadius(420);
    Flash->SetCastShadows(false);
    Flash->SetIntensity(0);
    Flash->RegisterComponent();
    FireGlow=Part(RootComponent,2,{0,0,0},{25,7,7},0xffb047,{},14);
    Trace=Part(RootComponent,2,{0,0,0},{95,.36,.36},0xffbe63,{},5);
    Animate(0);
}

void ABDR90::Animate(float Dt)
{
    Aim=FMath::FInterpConstantTo(Aim,Holder && Gun.Aiming ? 1.f : 0.f,Dt,5.4f);
    Hinge=FMath::FInterpConstantTo(Hinge,Holder && Gun.Open ? 1.f : 0.f,Dt,3.2f);
    const float Open=Hinge*Hinge*(3-2*Hinge);
    Pivot->SetRelativeRotation(FRotator(-38*Open,0,0));
    for (int I=0;I<2;++I)
    {
        int32 ID=I ? Gun.Right : Gun.Left;
        Sight[I]->SetVisibility(Gun.Selected==I);
        for (int K=0;K<2;++K) Shell[I][K]->SetVisibility(ID>=0 && ID%2==K,true);
    }
    if (Holder)
    {
        const FVector Eye=Holder->GetActorLocation()+FVector(0,0,68);
        const FRotator View=Holder->IsLocallyControlled() ? Holder->GetControlRotation() : Holder->GetBaseAimRotation();
        FVector At=FMath::Lerp(FVector(30,13,-11.6),FVector(30,0,-3.6),Aim);
        FRotator Rot=FMath::Lerp(FRotator(5,-8,0),FRotator(1.1,0,0),Aim);
        At=FMath::Lerp(At,FVector(34,4,-4),Open);
        Rot=FMath::Lerp(Rot,FRotator(10,-27,6),Open);
        const float Motion=FMath::Min(1.f,Holder->GetVelocity().Size2D()/260.f);
        At.Z+=FMath::Sin(GetWorld()->GetTimeSeconds()*11.f)*Motion*(1-Aim)*.85+Kick*2.;
        At.X-=Kick*5.;
        Rot.Pitch+=Kick*9.;
        Frame->SetWorldLocationAndRotation(Eye+View.RotateVector(At),View.Quaternion()*Rot.Quaternion());
    }
    else Frame->SetWorldLocationAndRotation(Drop,FRotator(0,-8,90));
    Kick=FMath::Max(0.f,Kick-Dt*4.6f);
    FireGlow->SetVisibility(Flare>0);
    Trace->SetVisibility(Flare>0);
    Flash->SetIntensity(Flare*380000.f);
    Flare=FMath::Max(0.f,Flare-Dt);
}
