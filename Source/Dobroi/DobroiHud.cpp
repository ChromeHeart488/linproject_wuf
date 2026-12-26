#include "DobroiPlayer.h"
#include "DobroiPost.h"
#include "BDR90.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"

void ADobroiHud::DrawHUD()
{
    Super::DrawHUD();
    ADobroiPlayer* Player=Cast<ADobroiPlayer>(GetOwningPawn());
    if (Player && Canvas && Player->Range())
    {
        auto* R=Player->Range();
        const auto& G=R->Gun;
        const float W=Canvas->SizeX,H=Canvas->SizeY,U=FMath::Min(W/1280.f,H/720.f);
        const FLinearColor Coal(.006f,.014f,.017f,.89f), Warm(1,.88f,.68f), Amber(1,.55f,.16f), Mint(.48f,.91f,.82f);
        UFont* Font=GEngine->GetMediumFont();
        auto Center=[&](FString Line,float Y,FLinearColor Color,float S=1.22f)
        {
            float A=0,B=0;
            GetTextSize(Line,A,B,Font,U*S);
            DrawText(Line,Color,(W-A)*.5f,Y,Font,U*S);
        };
        DrawRect(Coal,28*U,24*U,191*U,43*U);
        DrawRect(Amber,28*U,24*U,4*U,43*U);
        DrawText(TEXT("ТИР    /    BDR 90"),Warm,47*U,34*U,Font,1.4f*U);
        DrawRect(Coal,0,H-63*U,W,63*U);
        const float T=GetWorld()->GetTimeSeconds();
        if (Player==R->Holder)
        {
            if (G.Open)
            {
                auto Ammo=[](int ID){return ID<0 ? TEXT("пусто") : ID%2 ? TEXT("картечь") : TEXT("пуля");};
                DrawRect(Coal,W*.5f-273*U,H-153*U,546*U,82*U);
                Center(FString::Printf(TEXT("%s1   Левый   /   %s          %s2   Правый   /   %s"),
                    G.Selected==0 ? TEXT("► ") : TEXT(""),Ammo(G.Left),G.Selected ? TEXT("► ") : TEXT(""),Ammo(G.Right)),H-141*U,Warm,1.15f);
                Center(FString::Printf(TEXT("В запасе     %sПуля  × %d          %sКартечь  × %d"),
                    G.Kind ? TEXT("") : TEXT("► "),G.Count(0),G.Kind ? TEXT("► ") : TEXT(""),G.Count(1)),H-110*U,Amber,1.1f);
                Center(TEXT("1 / 2   Ствол       Колесо   Патрон       ЛКМ   Вставить       ПКМ   Вынуть       R   Закрыть"),H-41*U,Warm);
            }
            else
            {
                const bool Hit=T-R->HitTime<.29f;
                DrawRect(Hit ? Mint : Warm,W*.5f-1.5*U,H*.5f-1.5*U,3*U,3*U);
                if (Hit) for (int X:{-1,1}) for (int Y:{-1,1})
                    DrawLine(W*.5f+X*6*U,H*.5f+Y*6*U,W*.5f+X*12*U,H*.5f+Y*12*U,Mint,2*U);
                Center(TEXT("ЛКМ   Выстрел      ПКМ   Прицел      1 / 2   Ствол      R   Проверить      G   Положить      Backspace   Новая серия"),H-41*U,Warm);
            }
            if (T<Player->MessageUntil)
            {
                DrawRect(Coal,W*.5f-315*U,74*U,630*U,42*U);
                Center(Player->Message,85*U,Amber,1.1f);
            }
        }
        else if (R->Holder) Center(TEXT("Двустволка у игрока   /   ")+R->Holder->Hero(),H-41*U,Warm);
        else Center(R->CanPick(Player) ? TEXT("E   Взять двустволку") : TEXT("Подойдите к двустволке"),H-41*U,Mint);
        return;
    }
    auto* P=Player ? Player->Post() : nullptr;
    if (!P || !Canvas) return;
    if (P->bWest && DrawWest(Player,P)) return;
    const auto& S=P->State;
    const float W=Canvas->SizeX, H=Canvas->SizeY, U=FMath::Min(W/1280.f,H/720.f);
    if (U<=0) return;
    const float T=P->Now(), Age=T-P->ArchiveAt;
    const bool bDetail=P->InArchive() && Age>=7.8f;
    const bool bAt=P->Operator==Player, bNear=P->AtDesk(Player);
    const FLinearColor Ink(.008f,.016f,.016f,.93f), Ivory(.98f,.89f,.69f), Gold(1,.58f,.14f), Mint(.48f,1,.75f);
    UFont* Font=GEngine->GetMediumFont();
    auto Label=[&](FString Text,float X,float Y,FLinearColor Color,float Scale=1.f)
    {
        DrawText(Text,Color,X,Y,Font,Scale*U);
    };
    auto Banner=[&](FString Line,float Y,FLinearColor Color)
    {
        float Width=0,Height=0;
        GetTextSize(Line,Width,Height,Font,1.18f*U);
        const float X=(W-Width)*.5f;
        DrawRect(Ink,X-19*U,Y-8*U,Width+38*U,Height+16*U);
        Label(Line,X,Y,Color,1.18f);
    };
    if (bAt)
    {
        const float X=32*U,Y=126*U,D=472*U,B=D/Post06::Aspect;
        DrawRect(FLinearColor(0,0,0,.26f),X-22*U,Y-56*U,D+44*U,B+132*U);
        DrawRect(Ink,X-17*U,Y-53*U,D+34*U,B+117*U);
        DrawRect(Gold,X,Y-19*U,35*U,2*U);
        Label(bDetail ? TEXT("06    /    АРХИВ") : TEXT("06    /    ВНЕШНИЙ ПОСТ"),X,Y-43*U,Ivory,1.22f);
        if (S.bSix) Label(bDetail ? TEXT("20:45") : *Player->Hero(),X+D-88*U,Y-43*U,Gold,1.15f);
        DrawRect(FLinearColor(.002f,.005f,.004f,1),X,Y,D,B);
        if (S.bSix && P->Signal && T-P->LayerAt>.4f)
        {
            DrawTexture(P->Signal,X,Y,D,B,0,0,1,1,FLinearColor::White,BLEND_Opaque);
            for (int I=0; !bDetail && I<3; ++I)
            {
                const bool bMatch=(S.Mask()&(1<<I))!=0;
                const auto Base=Post06::Project(I,0,0);
                const float CX=X+D*.5f+Base.X*B,CY=Y+B*.5f+Base.Y*B;
                const float R=B*.0469f;
                auto Outline=[&](int K)
                {
                    if (I==0)
                    {
                        const double A=(K>16 ? 32-K : K)*UE_PI/16.;
                        return FVector2D(.48-(K<=16 ? 1.65 : .74)*FMath::Sin(A),1.22*FMath::Cos(A));
                    }
                    const double A=K*UE_PI/5.;
                    return FVector2D(FMath::Sin(A),-FMath::Cos(A))*(K%2 ? .43 : 1.);
                };
                if (!bMatch)
                {
                    for (int K=0; K<(I ? 10 : 32); ++K)
                    {
                        const auto A=Outline(K)*R, Z=Outline(K+1)*R;
                        DrawLine(CX+A.X,CY+A.Y,CX+Z.X,CY+Z.Y,S.bHint ? Gold : Ivory,1.6f*U);
                    }
                }
                else
                {
                    DrawLine(CX-7*U,CY+27*U,CX+7*U,CY+27*U,Mint,3*U);
                }
            }
            for (float Row=Y; Row<Y+B; Row+=4*U) DrawRect(FLinearColor(0,0,0,.09f),X,Row,D,U);
        }
        else if (S.bSix) DrawRect(Gold,X,Y+B*(1-FMath::Clamp((T-P->LayerAt)/.4f,0.f,1.f)),D,1.4f*U);
        else if (!S.bSix) Label(TEXT("[ 6 ]    ВКЛЮЧИТЬ КАМЕРУ"),X+117*U,Y+B*.46f,Gold,1.24f);
        Label(S.bLatched ? TEXT("СТОПОР   /   ЗАКРЕПЛЁН") : TEXT("СТОПОР"),X,Y+B+19*U,S.bLatched ? Mint : Ivory);
        Label(S.bPending ? TEXT("ОЖИДАНИЕ") : S.bLayer ? TEXT("НАЛОЖЕНИЕ   /   ВКЛ") : TEXT("НАЛОЖЕНИЕ"),
            X+254*U,Y+B+19*U,S.bLayer ? Gold : Ivory);
    }
    FString Prompt;
    if (!P->bWest && T<P->ReadyAt && !S.bSix)
        Prompt=TEXT("Крылов   /   У окна есть пост. Включите шестую. Я отсюда не вижу, кто у двери.");
    else if (bAt)
        Prompt=S.bSix ? TEXT("Q / E   Рукоять      Колесо   Кольцо      Пробел   Стопор      G   Наложение      F   Отойти") :
            TEXT("6   Выбрать камеру         F   Отойти");
    else if (P->AtDoor(Player))
    {
        if (!S.bLayer) Prompt=TEXT("F   Коснуться стены");
        else if (!S.bOpen) Prompt=Age>=23 && Age<29 && !S.bReplied ?
            TEXT("F   Открыть дверь       R   Ответить на стук") : TEXT("F   Открыть дверь");
    }
    else if (bNear && (!P->bWest || T>=P->ReadyAt))
        Prompt=P->Operator ? FString(TEXT("У пульта   /   "))+P->Operator->Hero() :
            S.bSix ? TEXT("F   Занять пульт") : TEXT("F   Занять пульт      6   Включить камеру");
    if (P->bWest && !bAt) Prompt.ReplaceInline(TEXT("F   "),TEXT("E   "));
    if (!Prompt.IsEmpty()) Banner(Prompt,H-63*U,Ivory);
    if (P->IsWriting()) Banner(TEXT("Идёт запись точки…"),H-111*U,Ivory);
    else if (S.bPending) Banner(TEXT("Проход нужен игроку. Выключение отложено"),H-111*U,Gold);
    else if (Player->MessageUntil>GetWorld()->GetTimeSeconds()) Banner(Player->Message,H-111*U,Gold);
    else if (P->NoticeUntil>T) Banner(P->Notice,H-111*U,Ivory);
    if (P->ChapterUntil>T) Banner(TEXT("Глава 2     /     Дядюшка посторожит"),42*U,Ivory);
    else if (P->InArchive())
        Banner(Age<16 ? TEXT("20:45     АРХИВ     /     [Играет шкатулка]") :
                Age<23 ? TEXT("20:45     АРХИВ     /     [Три удара по дереву]") :
                TEXT("20:45     /     АРХИВ"),42*U,Gold);
}
