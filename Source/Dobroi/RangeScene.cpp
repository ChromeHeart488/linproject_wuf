#include "BDR90.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

void ABDR90::BuildGallery()
{
    Shapes[0]=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    Shapes[1]=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Shapes[2]=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/G1/M_Enamel.M_Enamel"));
    const uint32 Pine=0x754837, Teal=0x275554, Iron=0x152327, Gold=0xd89647, Bone=0xffe8b4, Red=0xbe3228;
    auto Box=[&](FVector At,FVector Size,uint32 Tint,bool Solid=false,float Glow=.05f)
    {
        return Part(RootComponent,0,At,Size,Tint,FRotator::ZeroRotator,Glow,Solid);
    };
    auto Light=[&](FVector At,FLinearColor Tint,float Power,float Radius)
    {
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetupAttachment(RootComponent);
        L->SetRelativeLocation(At);
        L->SetLightColor(Tint);
        L->SetAttenuationRadius(Radius);
        L->SetIntensity(Power);
        L->SetCastShadows(false);
        L->RegisterComponent();
    };
    Box({3550,2550,-10},{1400,2500,20},0x634939,true);
    Box({3550,2550,410},{1400,2500,20},0x393634,true);
    for (int Y:{1310,3790})
    {
        Box(FVector(3550,Y,200),{1400,20,400},Teal,true);
        for (int X=2880;X<4250;X+=36) Box(FVector(X,Y+11,208),{29,4,376},Pine);
    }
    for (int X:{2860,4240})
    {
        const int Sign=X<3550 ? 1 : -1;
        Box(FVector(X,2550,200),{20,2500,400},0x928266,true);
        Box(FVector(X+Sign*11,2550,68),{5,2500,136},Teal);
        for (int Z:{12,131,140,350}) Box(FVector(X+Sign*15,2550,Z),{10,2500,4},Z==140 ? Gold : Iron);
        for (int Y=1430;Y<3800;Y+=240)
        {
            Box(FVector(X+Sign*21,Y,200),{22,24,400},Iron);
            Box(FVector(X+Sign*35,Y,213),{8,36,100},Teal);
            Box(FVector(X+Sign*40,Y,213),{3,7,74},Bone,false,3);
            Light(FVector(X+Sign*100,Y,224),{.34f,.67f,.76f},1100,390);
        }
    }
    for (int X=2880;X<4250;X+=44) Box(FVector(X,2550,.1),{1.35,2410,.2},Iron);
    for (int Y=1420;Y<3800;Y+=280)
    {
        Box(FVector(3550,Y,384),{1380,24,30},Iron);
        Box(FVector(3550,Y,.14),{1370,.85,.3},Iron);
        for (int X:{3200,3900})
        {
            Box(FVector(X,Y,362),{160,33,14},Teal);
            Box(FVector(X,Y,354),{143,18,4},Bone,false,3);
            Light(FVector(X,Y,315),{1,.69f,.41f},3300,560);
        }
    }
    for (int X:{3050,3300,3450,3650,3800,4050})
    {
        Box(FVector(X,2310,.39),{3,1940,.3},Gold);
        Box(FVector(X,2520,370),{5,2400,7},Iron);
        for (int Y=1460;Y<3280;Y+=140)
            Box(FVector(X,Y,.6),{22,5,.5},Bone);
    }
    Box({3550,3260,44},{1370,21,88},Teal,true);
    Box({3550,3260,90},{1370,56,8},Pine,true);
    Box({3550,3289,89},{1370,2,3},Gold);
    for (int X=2910;X<4240;X+=80) Box(FVector(X,3272,45),{9,8,84},Iron);
    Light({3430,3440,249},{1,.76f,.47f},2000,490);
    Light({3640,3575,216},{.38f,.65f,1},1400,440);
    const FVector Centers[]={{3550,2850,156},{3195,2670,164},{3905,2670,164},{3330,2180,221},{3770,2180,221}};
    for (int I=0;I<5;I++)
    {
        const FVector C=Centers[I];
        const double D=I==0 ? 112. : 135.;
        auto* Arm=Joint(RootComponent,{C.X,C.Y,342});
        const double Z=C.Z-342;
        Part(Arm,0,{0,-2,(Z+D*.48)*.5},{6,5,-Z-D*.48},Iron);
        Part(Arm,0,{0,0,Z+D*.48},{28,10,14},Gold);
        Box({C.X,C.Y,351},{70,24,18},Iron);
        Box({C.X,C.Y+13,352},{54,2,6},Gold,false,1);
        UStaticMeshComponent* Face=nullptr;
        for (int K=0;K<8;++K)
        {
            const double W=D*(1-K*.125);
            const uint32 Colors[]={Iron,Gold,Iron,Bone,Red,Bone,Red,Iron};
            auto* Ring=Part(Arm,1,{0,K ? 2.+K*.13 : 0,Z},{W,W,K ? .23 : 4.},Colors[K],{0,0,90},.17f,K==0);
            if (!K) Face=Ring;
        }
        Plates.Add({Arm,Face});
        Light(C+FVector(-55,150,95),{1,.86f,.68f},1750,330);
    }
}
