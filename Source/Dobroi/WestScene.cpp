#include "DobroiPost.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

// Coordinates in centimetres from the north-west corner, 13.2.
void ADobroiPost::BuildWest()
{
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Ball=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Enamel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/G1/M_Enamel.M_Enamel"));
    const uint32 Iron=0x192627, Ink=0x10181d, Tiles=0x807566, Stone=0xb6ad94, Jade=0x33605b;
    const uint32 Oak=0x703824, Gold=0xd79a4f, Wine=0x883732, White=0xffe8bd, Frost=0x72979a;
    int32 Index=0;
    TMap<uint64,UMaterialInstanceDynamic*> Swatches;
    auto Joint=[&](FVector At)
    {
        auto* C=NewObject<USceneComponent>(this);
        C->SetupAttachment(RootComponent);
        C->SetRelativeLocation(At);
        C->RegisterComponent();
        return C;
    };
    auto Box=[&](FVector At,FVector D,uint32 RGB,bool Solid=false,float Glow=.055f,USceneComponent* Parent=nullptr,bool Round=false)
    {
        auto* M=NewObject<UStaticMeshComponent>(this,*FString::Printf(TEXT("West_%04d"),Index++));
        if (Solid) M->SetNetAddressable();
        M->SetupAttachment(Parent ? Parent : RootComponent.Get());
        M->SetRelativeLocation(At);
        M->SetRelativeScale3D(D/100.);
        M->SetStaticMesh(Round ? Ball : Cube);
        M->SetCanEverAffectNavigation(false);
        M->SetCollisionEnabled(Solid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        M->SetCollisionResponseToAllChannels(ECR_Block);
        M->SetCastShadow(Solid);
        auto*& Finish=Swatches.FindOrAdd((uint64(RGB)<<32)+uint32(Glow*1000));
        if (!Finish)
        {
            Finish=UMaterialInstanceDynamic::Create(Enamel,this);
            auto C=FLinearColor::FromSRGBColor(FColor(0xff000000|RGB));
            Finish->SetVectorParameterValue("Paint",C);
            Finish->SetVectorParameterValue("Glow",C*Glow);
        }
        M->SetMaterial(0,Finish);
        M->RegisterComponent();
        return M;
    };
    auto Oval=[&](FVector X,FVector D,uint32 Color,USceneComponent* Part=nullptr)
    {
        return Box(X,D,Color,false,.07f,Part,true);
    };
    auto LampAt=[&](FVector X,float Power,bool Warm=true,float Radius=690)
    {
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetupAttachment(RootComponent);
        L->SetRelativeLocation(X);
        L->SetLightColor(Warm ? FLinearColor(1,.66f,.37f) : FLinearColor(.39f,.72f,.86f));
        L->SetIntensity(Power);
        L->SetAttenuationRadius(Radius);
        L->SetCastShadows(false);
        L->RegisterComponent();
    };
    auto Wall=[&](int X,int Y,int W,int D,uint32 Paint)
    {
        Box(FVector(X,Y,170),FVector(W,D,340),Stone,true);
        Box(FVector(X,Y,62),FVector(W+1,D+1,124),Paint);
        for (int Z:{8,119,128,316})
            Box(FVector(X,Y,Z),FVector(W+3,D+3,Z==8 ? 15 : 4),Z==128 ? Gold : Iron);
    };
    Box({1100,3300,-10},{3800,1800,20},Tiles,true);
    Box({1100,3300,350},{3800,1800,20},0x6b6c62,true);
    for (int X=-780;X<3000;X+=68) Box(FVector(X,3300,.05),{1.1,1790,.1},Iron);
    for (int Y=2420;Y<4200;Y+=68) Box(FVector(1100,Y,.05),{3780,1.1,.1},Iron);
    Wall(1100,2400,3800,20,Jade);
    Wall(-800,3300,24,1800,Iron);
    Wall(1100,4200,3800,20,Jade);
    Wall(0,2725,24,650,Jade);
    Wall(0,3750,24,900,Jade);
    Wall(600,2725,20,650,Jade);
    Wall(600,3750,20,900,Jade);
    Wall(1800,2712,20,625,Wine);
    Wall(1800,3588,20,625,Wine);
    Wall(2400,3900,1200,20,Wine);
    Wall(2200,4050,20,300,Iron);
    for (int X:{0,600,1800})
    {
        Box(FVector(X,3170,295),{32,300,90},Iron,true);
        for (int S:{-1,1}) Box(FVector(X,(X==1800 ? 3150 : 3175)+S*126,125),{34,9,250},Oak);
    }
    for (int X:{-500,-80,356,998,1500,2080,2660})
        for (int Y:{2700,3220,3710})
        {
            Box(FVector(X,Y,327),{127,42,12},Iron);
            for (int S:{-1,1}) Box(FVector(X,Y+10*S,320),{116,7,3},X>1800 ? White : 0xc4e9ec,false,2.3f);
            LampAt(FVector(X,Y,303),X<0 ? 1100.f : 2650.f,X>1800 || Y==2700);
        }
    // Canopy, ticket window, warm half-lit booth and a tray with unclaimed passes.
    Box({-14,2870,171},{8,337,166},Iron);
    Box({-20,2870,169},{5,314,148},Frost,false,.24f);
    for (int Y=2720;Y<3024;Y+=76) Box(FVector(-24,Y,171),{7,5,156},Iron);
    for (int Z:{98,203,242}) Box(FVector(-24,2870,Z),{9,319,6},Oak);
    Box({-42,2870,91},{80,345,8},Oak,true);
    Box({-73,2870,93},{10,345,4},Gold);
    Box({-41,2870,143},{11,63,78},Oak);
    Box({-48,2870,143},{5,55,70},0x442c24);
    Oval({-58,2946,99},{41,41,6},White);
    Oval({-58,2946,103},{20,15,5},0xd98546);
    Box({-59,2770,97},{40,87,4},Iron);
    for (int I=0;I<4;I++) SparePasses.Add(Box(FVector(-61,2742+I*18,100),{26,15,1},White));
    Box({-23,2870,273},{22,204,33},Jade);
    Box({-38,2870,255},{18,169,3},White,false,3);
    LampAt({-118,2920,205},1700,true,383);
    Box({-23,3535,151},{20,99,124},0x80543c);
    for (int Y:{3500,3535,3570}) Box(FVector(-35,Y,151),{6,6,119},Oak);
    for (int Y:{2510,3990}) Box(FVector(-650,Y,170),{32,32,340},Iron,true);
    Box({-778,3300,182},{6,1450,270},0x162d42);
    for (int Y=2620;Y<3970;Y+=109) Box(FVector(-768,Y,182),{9,7,275},Iron);
    Barrier=Box({600,3175,130},{15,250,260},Iron,true);
    Barrier->SetVisibility(false);
    Bars=Joint({600,3175,0});
    for (int Y=-120;Y<=120;Y+=20) Box(FVector(0,Y,117),{5,5,234},Iron,false,.07f,Bars);
    for (int Z:{9,94,218}) Box(FVector(0,0,Z),{9,250,9},Gold,false,.07f,Bars);
    Box({636,3175,270},{66,45,32},Iron);
    Recording=Box({669,3160,270},{5,8,8},0xff341c,false,4);
    // Four loudspeakers and the closed studio entrance.
    for (const FVector& X:{FVector(656,2800,228),FVector(656,3410,228),FVector(1766,2830,228),FVector(1766,3810,228)})
    {
        Box(X,{35,52,61},Oak);
        for (int S=-4;S<=4;S++) Box(X+FVector(0,0,S*5),{37,48,3},Ink);
    }
    Box({762,2710,42},{68,345,8},Oak,true);
    for (int Y:{2570,2850}) Box(FVector(762,Y,21),{65,13,42},Iron,true);
    Box({1610,3610,141},{317,21,282},Jade,true);
    Box({1610,3597,161},{226,5,108},White);
    for (int K=0;K<6;K++) Box(FVector(1570+K*17,3593,150),{2,2,45},Wine);
    Box({1655,3593,142},{73,3,7},Wine);
    Box({1655,3593,142},{9,3,55},Wine);
    for (int X:{1937,2063})
    {
        Box(FVector(X,4185,126),{124,14,252},Oak);
        Box(FVector(X,4174,174),{91,9,93},Frost);
        Box(FVector(X<2000 ? 1981 : 2019,4165,105),{8,12,43},Gold);
    }
    Box({2000,4182,273},{184,16,37},Ink);
    StudioLamp=Box({2000,4172,273},{173,5,24},0xcc2218,false,1.3f);
    WetPrint=Oval({2017,4166,132},{26,3,29},0x381717);
    LampAt({1990,4030,210},1640,true,408);
    // Editorial room. Keep the newspaper and the shared cell out of the route.
    Box({2370,2750,78},{533,126,9},Oak,true);
    for (int X:{2130,2610}) for (int Y:{2700,2800}) Box(FVector(X,Y,39),{11,11,78},Oak,true);
    Oval({2250,2750,86},{128,99,10},White);
    Box({2250,2750,99},{95,72,21},0xeec88d);
    for (int S:{-1,1}) for (int J:{-1,1})
        for (int K:{0,1,2}) Box(FVector(2250+27*S,2750+19*J,112),{24,5,5},Wine)->SetRelativeRotation(FRotator(0,K*60,0));
    Box({2340,2780,84},{55,5,2},0xafbebe);
    Box({2369,2780,84},{19,7,4},Ink);
    Box({2573,2759,125},{126,78,87},Oak,true);
    Box({2573,2801,125},{114,8,73},Ink);
    Oval({2586,2806,126},{85,12,64},Frost);
    Box({2529,2808,124},{15,3,54},Iron);
    for (int Z:{115,137}) Oval(FVector(2528,2812,Z),{11,8,11},Gold);
    Box({2580,2820,50},{117,76,7},Oak,true);
    for (int X:{2520,2640}) Box(FVector(X,2820,60),{7,75,26},Oak);
    DryCell=Joint({2580,2840,58});
    Box({0,0,0},{37,15,12},Gold,false,.3f,DryCell);
    Box({0,0,0},{19,16,13},Ink,false,.15f,DryCell);
    Box({2520,3880,163},{158,4,183},0xd5c699);
    Cutout=Joint({2520,3876,163});
    Box({0,0,0},{139,4,166},White,false,.09f,Cutout);
    for (int I=0;I<16;I++)
        Box(FVector(I%3==1 ? 8 : 0,-3,68-9*I),FVector(I%3==1 ? 104 : 118,1,I==0 ? 6 : 2),I==2 ? Wine : Iron,false,.05f,Cutout);
    Box({2520,3854,268},{174,39,10},Iron);
    Box({2520,3854,261},{152,28,4},White,false,3);
    LampAt({2520,3708,218},1750,true,342);
    Box({2850,3150,.5},{1570,145,.7},Wine);
    for (int Y:{3088,3212}) Box(FVector(2850,Y,1),{1570,4,.3},Gold);
    // Opaque recessed booth. A blind return masks the left side at oblique angles.
    Box({4183,3195,128},{19,248,256},Iron);
    Box({4170,3099,163},{6,160,171},Frost,false,.38f);
    Box({4168,3266,125},{9,129,250},Oak);
    Box({4155,3219,106},{18,19,6},Gold);
    Engineer=Joint({4138,3091,0});
    FaceProfile=Joint({});
    FaceProfile->AttachToComponent(Engineer,FAttachmentTransformRules::KeepRelativeTransform);
    FaceProfile->SetRelativeLocation({0,0,173});
    Oval({0,0,0},{36,34,49},0x635143,FaceProfile);
    Oval({-16,-2,-1},{9,9,13},0x574132,FaceProfile);
    Oval({-17,-8,5},{3,6,3},Ink,FaceProfile);
    Oval({-13,-9,10},{10,12,3},Ink,FaceProfile);
    Oval({-15,-2,-9},{5,15,3},0x33241c,FaceProfile);
    Oval({0,0,19},{38,37,23},0x191c21,FaceProfile);
    Oval({7,0,9},{27,38,38},0x191c21,FaceProfile);
    Oval({-8,-16,0},{7,5,11},0x635143,FaceProfile);
    Box({-17,0,137},{9,22,25},Stone,false,.06f,Engineer);
    Box({-23,0,128},{4,6,30},Wine,false,.1f,Engineer);
    Oval({0,0,109},{56,76,98},Iron,Engineer);
    Oval({-10,-29,136},{18,22,66},Ink,Engineer);
    Handset=Joint({});
    Handset->AttachToComponent(Engineer,FAttachmentTransformRules::KeepRelativeTransform);
    Box({-15,-21,0},{9,11,38},Ink,false,.07f,Handset);
    Oval({-16,-24,-2},{14,15,20},0x635143,Handset);
    for (int Z:{-17,17}) Oval(FVector(-15,-20,Z),{15,19,15},Ink,Handset);
    Box({4120,3126,153},{75,61,207},Iron,true);
    Box({4120,3013,145},{75,24,242},Iron,true);
    Box({4090,3099,73},{84,173,146},Jade,true);
    Box({4090,3099,240},{84,173,34},Iron,true);
    Box({4049,3099,144},{5,175,6},Gold);
    Box({4072,3100,259},{60,165,5},White,false,2);
    LampAt({3978,3180,218},1325,false,351);
    LampAt({4104,3058,193},120,true,132);
    // Under-cabinet light and a stylised reserve broadcast on the small CRT.
    LampAt({2572,2890,90},136,true,184);
    Box({2587,2812,125},{69,2,45},0x284653,false,.4f);
    Oval({2596,2814,126},{29,2,29},White);
    Box({2596,2815,126},{23,2,23},0x284653,false,.4f,nullptr,true);
    for (int X:{2567,2575}) Box(FVector(X,2814,X==2567 ? 136 : 117),{5,1,5},Gold,false,2)->SetRelativeRotation(FRotator(45,0,0));
    for (int K=-5;K<=5;K++)
        Box(FVector(2587,2817,125+4*K),{63,.25,.45},Ink);
    LampAt({2260,2860,197},900,true,350);
    for (int I=0;I<10;I++)
    {
        auto* Bead=Oval(FVector(762+19*FMath::Sin(I*.628),2710+34*FMath::Cos(I*.628),46.8),{16,10,3},Frost);
        Bead->SetVisibility(false);
        Water.Add(Bead);
    }
    for (int S:{-1,1}) for (int J:{-1,1})
        Shadows.Add(Oval(FVector(2250+27*S,2750+19*J+4,109.8),{23,17,.7},Oak));
    Box({2215,3810,81},{182,99,9},Oak,true);
    for (int X:{2140,2290}) Box(FVector(X,3810,40),{12,83,80},Iron,true);
    Box({2215,3805,88},{96,61,6},Jade);
    Box({2215,3805,92},{89,56,3},White);
    for (int I=0;I<5;I++) Box(FVector(2215,3787+I*7,94),{74,1,.4},Ink);
    PageCorner=Box({2254,3824,94},{18,19,.5},White);
    Thumb=Oval({2248,3820,96},{9,14,1},Oak);
    Thumb->SetVisibility(false);
    for (int I=0;I<=5;I++)
    {
        auto* Finger=Oval({2715,3884,174},I ? FVector(9,2,I==3 ? 59 : 46) : FVector(53,2,61),0x57312a);
        Finger->SetVisibility(false);
        Palm.Add(Finger);
    }
    for (int I=0;I<7;I++)
    {
        Box(FVector(1940+I*125,2418,185),{98,14,123},Oak);
        Box(FVector(1940+I*125,2426,185),{86,3,111},I%2 ? Jade : Wine);
        for (int J=0;J<4;++J)
            Box(FVector(1940+I*125,2429,162+J*13),{63,2,4},White);
        Box(FVector(1940+I*125,2429,219),{25,3,25},Gold)->SetRelativeRotation(FRotator(45,0,0));
    }
}
