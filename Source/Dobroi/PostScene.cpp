#include "DobroiPost.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/App.h"
#include "Components/AudioComponent.h"

void ADobroiPost::BuildRoom()
{
    using C=FLinearColor;
    auto Paint=[](uint32 RGB){ return C::FromSRGBColor(FColor(RGB | 0xff000000)); };
    const C Iron=Paint(0x243637), Oak=Paint(0x855037), Brass=Paint(0xe3ab57);
    const C Linen=Paint(0xeaddb8), Ink=Paint(0x121b1b), Rug=Paint(0x8d3630);
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Enamel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/G1/M_Enamel.M_Enamel"));
    TMap<FLinearColor,UMaterialInstanceDynamic*> Paints;
    int32 PartNumber=0;
    auto Box=[&](FVector At,FVector Size,C Color,bool bSolid=false,float Glow=0.f)
    {
        // CharacterMovement sends its movement base by name. Build the same
        // named parts on all peers, without replicating a second set of meshes.
        const FName Name(*FString::Printf(TEXT("G1_Part_%03d"),PartNumber++));
        auto* Mesh=NewObject<UStaticMeshComponent>(this,Name);
        Mesh->SetNetAddressable();
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetStaticMesh(Cube);
        Mesh->SetRelativeLocation(At);
        Mesh->SetRelativeScale3D(Size/100.);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        Mesh->SetCollisionResponseToAllChannels(ECR_Block);
        Mesh->SetCastShadow(bSolid);
        if (Enamel)
        {
            Color.A=Glow;
            auto*& M=Paints.FindOrAdd(Color);
            if (!M)
            {
                M=UMaterialInstanceDynamic::Create(Enamel,this);
                M->SetVectorParameterValue("Paint",Color);
                M->SetVectorParameterValue("Glow",Color*(Glow+.046f));
            }
            Mesh->SetMaterial(0,M);
        }
        Mesh->RegisterComponent();
        return Mesh;
    };

    // 13.2: outside of the local slice is closed off until G2.
    Box({3600,3000,-10},{1200,1800,20},Paint(0x67533f),true);
    Box({3600,3000,351},{1200,1800,18},Linen,true);
    auto Wall=[&](int X,int Y,int W,int D)
    {
        Box(FVector(X,Y,170),FVector(W,D,340),WallPaint,true);
        Box(FVector(X,Y,58),FVector(W+1,D+1,116),LowerPaint);
        Box(FVector(X,Y,116),FVector(W+2,D+2,4),Iron);
        Box(FVector(X,Y,7),FVector(W+2,D+2,14),Iron);
    };
    if (bWest)
    {
        Wall(3000,2562,18,925);
        Wall(3000,3588,18,625);
        Box({3000,3150,294},{18,250,98},WallPaint,true);
    }
    else Wall(3000,3000,18,1800);
    Wall(4200,3000,18,1800);
    Wall(3600,3900,1200,18); Wall(3600,2100,1200,18);
    Wall(3225,2400,450,22); Wall(3925,2400,550,22);
    Wall(3160,3000,320,18); Wall(3850,3000,120,18);
    Box({3555,3000,42},{470,18,84},LowerPaint,true);
    Box({3555,3000,301},{470,18,80},WallPaint,true);
    for (int Z : {84,260}) Box(FVector(3555,3000,Z),{470,29,7},Iron,true);
    for (int X : {3320,3790}) Box(FVector(X,3000,172),{7,23,176},Iron,true);
    Box({3550,2400,297},{200,22,88},WallPaint,true);
    Box({3550,2699,.55},{154,598,1},Rug);
    for (int X : {3481,3619})
    {
        Box(FVector(X,2699,1.2),{4,598,.3},Brass);
        Box(FVector(X+6,2699,1.2),{1,598,.3},Linen);
    }
    for (int I=0; I<12; ++I)
        Box(FVector(3550,2420+I*50,1.2),{12,12,.25},Brass)->SetRelativeRotation(FRotator(0,45,0));
    for (int Y=2140; Y<3900; Y+=60)
        Box(FVector(3600,Y,.05),{1190,1,.08},Ink);
    // Service corridor: skirting, conduit bends and the return line at the threshold.
    for (int X=3100;X<4200;X+=90) Box(FVector(X,3000,.10),{.6,1770,.08},Ink);
    for (int X : {3030,4180})
        for (int Z : {267,275}) Box(FVector(X,3000,Z),{4,1760,4},Iron);
    for (int X : {3175,3890})
    {
        Box(FVector(X,2416,154),{72,7,98},Iron,true);
        Box(FVector(X,2420,154),{66,2,92},Paint(0x475f54));
        for (int K=0; K<6;++K) Box(FVector(X,2422,180-K*4),{42,2,1.5},Ink);
        Box(FVector(X+24,2423,140),{3,3,16},Brass);
        Box(FVector(X,2415,273),{5,6,138},Iron);
    }
    for (int X : {3350,3750})
        Box(FVector(X,3000,86),{8,32,3},Brass);
    for (int Y : {2240,2680,3250,3700})
    {
        Box(FVector(3540,Y,335),{155,32,10},Iron);
        for (int Side : {-1,1})
            Box(FVector(3540,Y+Side*7,328),{140,6,4},Linen,false,3);
        auto* Light=NewObject<UPointLightComponent>(this);
        Light->SetupAttachment(RootComponent);
        Light->SetRelativeLocation(FVector(3540,Y,287));
        Light->SetLightColor(Y==2680 ? C(1,.74f,.43f) : (Y==2240 ? C(.38f,.69f,.82f) : C(.65f,.88f,.81f)));
        if (Y==2680) HallLight=Light;
        Light->SetAttenuationRadius(650);
        Light->SetIntensity(Y==3700 ? 1500.f : 2450.f);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    }
    auto Accent=[&](FVector Pos,C Tint,float Radius)
    {
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetupAttachment(RootComponent);
        L->SetRelativeLocation(Pos);
        L->SetLightColor(Tint);
        L->SetAttenuationRadius(Radius);
        L->SetCastShadows(false);
        L->SetIntensity(0);
        L->RegisterComponent();
        return L;
    };
    FloorLight=Accent({3550,2450,22},C(1,.56f,.19f),290);
    ConsoleLight=Accent({3510,3412,134},C(1,.64f,.33f),215);
    // Open leaf collision never sweeps a character. The centre stays traversable.
    OpenBlock=Box({3452,2302,121},{12,196,242},Oak,true);
    OpenBlock->SetVisibility(false);
    OpenBlock->SetCastShadow(false);
    Plaster=Box({3550,2400,127},{200,22,254},WallPaint,true);
    Plaster->SetHiddenInSceneCapture(true);
    Trim.Add(Box({3550,2400,58},{199,23,116},LowerPaint));
    Trim.Add(Box({3550,2400,116},{198,24,4},Iron));
    Trim.Add(Box({3550,2400,7},{198,24,14},Iron));
    for (UStaticMeshComponent* M : Trim) M->SetHiddenInSceneCapture(true);
    Door=Box({3550,2400,121},{196,12,242},Oak,true);
    Frame.Add(Box({3550,2400,248},{200,24,12},Iron));
    for (int Side : {-1,1})
        Frame.Add(Box(FVector(3550+Side*96,2400,124),{8,25,248},Iron));
    auto Detail=[&](FVector P,FVector D,C Tint)
    {
        auto* M=Box(P,D,Tint);
        M->AttachToComponent(Door,FAttachmentTransformRules::KeepWorldTransform);
        Details.Add(M);
    };
    for (int Z : {41,138,218}) Detail(FVector(3550,2407,Z),{167,2,5},Iron);
    for (int X : {3468,3632}) Detail(FVector(X,2407,130),{4,2,180},Iron);
    Detail({3620,2410,104},{18,7,5},Brass);
    Detail({3550,2392,160},{128,3,22},Linen);
    Slit=Box({3550,2414,2.5},{186,3,4},Brass,false,4);
    Shade=Box({3550,2416,2.6},{1,4,4},Ink);
    Thread=Box({3546,2431,1.7},{1.2,35,1},Linen,false,.5f);
    Box({3546,2299,1},{1,201,.5},Linen,false,.3f);
    for (int X : {3458,3642})
    {
        Frame.Add(Box(FVector(X,2414,122),{3,3,238},Brass));
        Frame.Add(Box(FVector(X,2414,14),{10,3,22},Iron));
    }
    for (int X : {3490,3610}) Detail(FVector(X,2408,178),{2,2,74},Brass);
    Detail({3620,2409,100},{10,4,24},Iron);
    Detail({3625,2414,106},{20,4,4},Brass);
    for (int X : {3544,3553}) Fingers.Add(Box(FVector(X,2412,3.2),{4,19,4},Paint(0xde9874)));
    for (auto& Finger : Fingers)
    {
        Finger->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        auto* Nail=Box(Finger->GetComponentLocation()+FVector(0,5,1.85),{2.6,4,.36},Linen);
        Nail->AttachToComponent(Finger,FAttachmentTransformRules::KeepWorldTransform);
    }
    // Outlines at the actual calibrated projection plane, visible through the observation window.
    auto Stroke=[&](FVector2D From,FVector2D To,bool bMoon)
    {
        const auto Mid=(From+To)*.5;
        auto* M=Box({3550+Mid.X,2420,Post06::CameraHeight+Mid.Y},{(To-From).Size()+1,2,3},bMoon ? Brass : Linen,false,.55f);
        M->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(FMath::Atan2(To.Y-From.Y,To.X-From.X)),0,0));
        if (bMoon) Paper.Add(M);
    };
    for (int I=1; I<3; ++I)
    {
        auto Point=[I](int J)
        {
            const double A=J*UE_PI/5;
            return Post06::Mark(I)+FVector2D(FMath::Sin(A),FMath::Cos(A))*(J%2 ? 8 : 20);
        };
        for (int J=0; J<10; ++J) Stroke(Point(J),Point(J+1),false);
    }
    for (int J=0; J<16; ++J)
    {
        auto Crescent=[](int K,bool bInner)
        {
            const double T=K/16.;
            return Post06::Mark(0)+FVector2D(9-(bInner ? 14 : 31)*FMath::Sin(T*UE_PI),23*FMath::Cos(T*UE_PI));
        };
        for (bool Inner : {false,true}) Stroke(Crescent(J,Inner),Crescent(J+1,Inner),true);
    }

    // Movable console and monitor. Hide the whole desk from its own camera.
    auto Panel=[&](FVector P,FVector D,C Tint,float Glow=0.f)
    {
        auto* M=Box(P,D,Tint,false,Glow);
        M->SetHiddenInSceneCapture(true);
        return M;
    };
    auto* Table=Box({3550,3360,42},{215,88,84},Iron,true);
    Table->SetHiddenInSceneCapture(true);
    Panel({3550,3360,84},{218,90,5},Oak);
    Panel({3487,3346,118},{88,46,68},Ink);
    Panel({3487,3370,119},{81,4,62},Iron);
    Glass=Panel({3487,3373,119},{75,1,56.25},Ink);
    DarkGlass=Glass->GetMaterial(0);
    for (int I=0; I<10; ++I) Panel(FVector(3458+I*5,3373,88.5),{3,1,1.5},Brass);
    for (int X : {3448,3526})
        for (int Z : {90,148}) Panel(FVector(X,3373,Z),{2,1,2},Brass);
    for (int I=0; I<14; ++I) Panel(FVector(3454+I*5,3344,152.5),{2,22,1},Iron);
    Panel({3487,3374,151},{17,2,2},Brass);
    for (int I=0; I<4; ++I)
    {
        Panel(FVector(3540+I*14,3342,88),{9,9,4},Iron);
        Panel(FVector(3540+I*14,3342,91),{6,6,3},I==0 ? Rug : Linen);
    }
    for (int I=0; I<8; ++I) Panel(FVector(3618+I*3,3343,87.5),{1.6,20,1},Ink);
    Panel({3581,3374,91},{115,49,9},LowerPaint);
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Panel({3543,3376,96},{15,17,5},Ink);
    Lever=Panel({3543,3376,108},{3,3,30},Brass);
    Lever->SetStaticMesh(Cylinder);
    auto* Grip=Panel({3543,3376,123},{11,11,11},Oak);
    Grip->SetStaticMesh(Sphere);
    Grip->AttachToComponent(Lever,FAttachmentTransformRules::KeepWorldTransform);
    Panel({3572,3376,97},{25,25,4},Brass)->SetStaticMesh(Cylinder);
    Dial=Panel({3572,3376,101},{20,20,10},Linen);
    Dial->SetStaticMesh(Cylinder);
    auto* Index=Panel({3572,3382,106.2},{1.5,8,.6},Ink);
    Index->AttachToComponent(Dial,FAttachmentTransformRules::KeepWorldTransform);
    Panel({3600,3376,96},{13,20,3},Iron);
    Panel({3626,3376,96},{24,24,3},Ink);
    Latch=Panel({3600,3376,100},{9,16,13},Rug);
    Key=Panel({3626,3376,99},{20,20,8},Brass);
    Panel({3512,3390,90},{19,17,7},Iron);
    Selector=Panel({3512,3390,95},{15,13,5},Linen);
    Lamp=Panel({3512,3390,98},{14,12,1},Brass,1.35f);
    for (int I=-5; I<=5; ++I)
    {
        const double A=I*.31;
        auto* Tick=Panel({3572+14*FMath::Sin(A),3376+14*FMath::Cos(A),95.9},{.7,I==0 ? 4. : 2.,.8},Linen);
        Tick->SetRelativeRotation(FRotator(0,-FMath::RadiansToDegrees(A),0));
    }
    for (int X : {3530,3633})
        for (int Y : {3355,3393}) Panel(FVector(X,Y,96),{2,2,1},Brass)->SetStaticMesh(Cylinder);
    for (int X : {3593,3607}) Panel(FVector(X,3376,99),{2,22,7},Brass);
    Panel({3626,3376,103.4},{10,1,.8},Iron)->AttachToComponent(Key,FAttachmentTransformRules::KeepWorldTransform);
    Panel({3512,3397,96},{5,.5,1},Ink)->AttachToComponent(Selector,FAttachmentTransformRules::KeepWorldTransform);
    ArchiveSign=Panel({3487,3360,157},{56,14,9},Rug,2);
    for (int I=0; I<7; ++I) Panel(FVector(3538+I*5,3397,92),{2,2,4},Ink);

    if (FApp::CanEverRender())
    {
        Signal=NewObject<UTextureRenderTarget2D>(this);
        Signal->RenderTargetFormat=RTF_RGBA8_SRGB;
        Signal->InitAutoFormat(800,600);
        Signal->UpdateResourceImmediate(true);
        Camera->TextureTarget=Signal;
        Camera->bAlwaysPersistRenderingState=true;
        if (auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/G1/M_CRT.M_CRT")))
        {
            CRT=UMaterialInstanceDynamic::Create(Mat,this);
            CRT->SetTextureParameterValue("Feed",Signal);
        }
    }
}


void ADobroiPost::Rebound_Implementation()
{
    PressAt=Now();
    Effect("Reject",Post06::Desk);
}

void ADobroiPost::Refresh()
{
    if (!Door) return;
    // bArchive is the permanent story flag. ArchiveAt drives only the current performance.
    if (HasAuthority() && (State.bOpen || !State.bLayer)) ArchiveAt=-100;
    auto Block=[](UStaticMeshComponent* Mesh,bool bCollision)
    {
        Mesh->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    };
    Block(Plaster,!State.bLayer);
    Block(Door,State.bLayer && !State.bOpen);
    Block(OpenBlock,State.bOpen);
    if (bInitialized && !bSilentRestore)
    {
        if (State.bSix!=Previous.bSix || (State.Touches==2 && Previous.Touches!=2))
            Effect("Selector",Post06::Desk);
        if (State.Angle!=Previous.Angle || State.Scale!=Previous.Scale) Effect("Dial",Post06::Desk,.32f);
        if (State.bLatched!=Previous.bLatched) Effect("Latch",Post06::Desk);
        if (State.bLayer!=Previous.bLayer) Effect("Relay",Post06::Desk);
        if (State.bOpen && !Previous.bOpen) Effect("Open",Post06::Threshold);
        if (State.bReplied && !Previous.bReplied) Effect("Answer",Post06::Threshold);
        const uint8 NewPairs=State.Mask() & ~Previous.Mask();
        for (int I=0; I<3; ++I) if (NewPairs & (1<<I)) Effect("Click",Post06::Desk,.6f);
    }
    if (bSilentRestore || !bInitialized)
    {
        VisualAngle=State.Angle; VisualScale=State.Scale;
        VisualKey=State.bLayer; VisualStop=State.bLatched;
        LastLayer=LayerAt;
        LastArchiveAge=-1;
    }
    bInitialized=true;
    Previous=State;
    Animate(0);
    CaptureDelay=0;
    if (HasAuthority()) ForceNetUpdate();
    OnPostChanged(State);
}

void ADobroiPost::Animate(float Delta)
{
    const float T=Now(),Age=T-ArchiveAt,Phase=T-LayerAt;
    auto Ease=[](float V) { return FMath::SmoothStep(0.f,1.f,V); };
    auto Follow=[Delta](float& V,float Target,float Rate)
    {
        V=FMath::Lerp(V,Target,1.f-FMath::Exp(-Delta*Rate));
        if (FMath::Abs(V-Target)<.003f) V=Target;
    };
    Follow(VisualAngle,State.Angle,23);
    Follow(VisualScale,State.Scale,20);
    Follow(VisualStop,State.bLatched ? 1.f : 0.f,15);
    Follow(VisualKey,State.bPending ? .45f : State.bLayer || T-PressAt<.13f ? 1.f : 0.f,24);
    const float Tilt=VisualAngle*1.6f;
    Lever->SetRelativeRotation(FRotator(Tilt,0,0));
    Lever->SetRelativeLocation(FVector(3543,3376,96)+Lever->GetUpVector()*13);
    Dial->SetRelativeRotation(FRotator(0,VisualScale*6,0));
    Latch->SetRelativeLocation(FVector(3600,3376,100+9*VisualStop));
    Key->SetRelativeLocation(FVector(3626,3376,99-3*VisualKey));
    Selector->SetRelativeLocation(FVector(3512,3390,State.bSix ? 92 : 95));
    Lamp->SetVisibility(T>=ReadyAt && !State.bSix);
    ArchiveSign->SetVisibility(InArchive());
    const bool bReveal=State.bLayer && (Phase>=.44f || State.bOpen);
    const bool bSlit=State.bLayer && !State.bOpen;
    Plaster->SetVisibility(!bReveal);
    for (auto& M : Trim) M->SetVisibility(!bReveal);
    Door->SetVisibleInSceneCaptureOnly(!bReveal);
    for (auto& M : Details) M->SetVisibleInSceneCaptureOnly(!bReveal);
    for (auto& M : Frame) M->SetVisibleInSceneCaptureOnly(!bReveal);
    for (auto& M : Paper) M->SetVisibleInSceneCaptureOnly(bReveal);
    const double Swing=State.bOpen ? Ease((T-OpenAt)/.42f)*UE_HALF_PI : 0.;
    Door->SetRelativeLocationAndRotation(FVector(3452+98*FMath::Cos(Swing),2400-98*FMath::Sin(Swing),121),
        FRotator(0,-FMath::RadiansToDegrees(Swing),0));
    Slit->SetVisibility(bSlit);
    Slit->SetRelativeScale3D(FVector(.01+1.85*Ease(Phase/.35f),.03,.04));
    if (bReveal && LayerAt!=LastLayer) { LastLayer=LayerAt; Effect("Latch",Post06::Threshold); }
    const bool bArchive=InArchive();
    const float Cover=Ease(Age/8.f)*(1-Ease((Age-29)/5.f));
    Shade->SetVisibility(bArchive);
    Shade->SetRelativeScale3D(FVector(.01+.63*Cover,.04,.04));
    const float Light=State.bLayer ? Ease(Phase/.5f)*(1-Ease((Phase-.55f)/.9f)) : 0;
    FloorLight->SetIntensity(bSlit ? 155+900*Light-60*Cover : 0);
    ConsoleLight->SetIntensity((State.bSix ? 138 : 44)+16*FMath::Sin(T*2.3f)-36*Light);
    HallLight->SetIntensity(2220+100*FMath::Sin(T*1.1f)-800*Light-(bArchive ? 410*Cover : 0));
    const float Reach=Ease((Age-8)/1.5f)*(1-Ease((Age-(State.bReplied ? 29 : 32))/2.7f));
    const float Tug=Age<16 ? FMath::Sin(Age*3)*Ease((Age-9)/2.f) : Age>=29 && Age<32 && !State.bReplied ? 3*Ease((Age-29)/3) : 0;
    const float Tap=!State.bReplied ? Ease((Age-23)/.17f)*(1-Ease((Age-23.17f)/.15f)) : 0;
    for (int I=0; I<Fingers.Num(); ++I)
    {
        Fingers[I]->SetVisibility(bArchive && Reach>0,true);
        Fingers[I]->SetRelativeLocation(FVector(3545+8*I,2400+Reach*(19-I*4)-(I ? 0 : Tug*1.7f),3.2+(I ? 0 : Tap*3)));
    }
    Thread->SetRelativeLocation(FVector(3546+(bArchive ? Tug : 0),2431,1.7));
    Thread->SetRelativeRotation(FRotator(0,bArchive && Age>=32 && !State.bReplied ? 18.f : 0.f,0));
    const bool bDetail=bArchive && Age>=7.8f;
    Camera->SetRelativeLocation(bDetail ? FVector(3550,2545,70) : FVector(3550,3360,Post06::CameraHeight));
    Camera->SetRelativeRotation(bDetail ? FRotator(-26,-90,0) : FRotator(0,-90+VisualAngle*.25,0));
    Camera->FOVAngle=bDetail ? 38.f : FMath::RadiansToDegrees(2.f*FMath::Atan(Post06::HalfWidth/(Post06::Depth*(1.f+.025f*VisualScale))));
}

void ADobroiPost::UpdateScene(float Delta)
{
    Animate(Delta);
    const float Age=Now()-ArchiveAt;
    ArchiveSound(Age,InArchive());
    LastArchiveAge=Age;
    if (Signal && State.bSix && (CaptureDelay-=Delta)<=0)
    {
        CaptureDelay=Operator || InArchive() ? .033f : .09f;
        Camera->CaptureScene();
    }
    UMaterialInterface* Screen=CRT && State.bSix && Now()-LayerAt>.4f ? static_cast<UMaterialInterface*>(CRT.Get()) : DarkGlass.Get();
    if (Screen && Glass->GetMaterial(0)!=Screen) Glass->SetMaterial(0,Screen);
}
