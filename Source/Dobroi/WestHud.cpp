#include "DobroiPlayer.h"
#include "DobroiPost.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"

bool ADobroiHud::DrawWest(ADobroiPlayer* Player,ADobroiPost* P)
{
    const float W=Canvas->SizeX,H=Canvas->SizeY,U=FMath::Min(W/1280.f,H/720.f);
    const float DX=(W-1280*U)/2,DY=(H-720*U)/2,T=P->Now();
    const auto& S=P->West;
    const int HId=Player->Seat;
    auto RGB=[](uint32 C){return FLinearColor::FromSRGBColor(FColor(C|0xff000000));};
    const auto Gold=RGB(0xffc978), Milk=RGB(0xf7e7c1), Teal=RGB(0xa7d9ca), Grey=RGB(0xbdbdb1);
    const auto Ink=RGB(0x132525), Dark=RGB(0x0c1b1d), Rust=RGB(0x954333), Card=RGB(0x23383a);
    auto* Font=GEngine->GetMediumFont();
    auto Rect=[&](float X,float Y,float A,float B,FLinearColor Color)
    { DrawRect(Color,DX+X*U,DY+Y*U,A*U,B*U); };
    auto Line=[&](FString Str,float X,float Y,float Size,FLinearColor Color)
    { DrawText(Str,Color,DX+X*U,DY+Y*U,Font,U*Size); };
    auto Strip=[&](FString Str,float Y,FLinearColor Color)
    {
        if (Str.IsEmpty()) return;
        float A=0,B=0;
        GetTextSize(Str,A,B,Font,1.35f*U);
        float X=640-A/U*.5f;
        Rect(X-18,Y-10,A/U+36,41,Dark);
        Line(Str,X,Y,1.35f,Color);
    };
    auto Feedback=[&]()
    {
        if (Player->MessageUntil>GetWorld()->GetTimeSeconds()) Strip(Player->Message,642,Gold);
        else if (P->NoticeUntil>T) Strip(P->Notice,642,Gold);
    };
    const TCHAR* Names[]={TEXT("Виктор Соколов"),TEXT("Елена Морозова"),TEXT("Алексей Воронов"),TEXT("Ирина Белова")};
    const TCHAR* Jobs[]={TEXT("Электромеханик"),TEXT("Журналистка"),TEXT("Милиционер"),TEXT("Медицинская сестра")};
    const TCHAR* Levels[]={TEXT("Сюжетная"),TEXT("Обычная"),TEXT("Тяжёлая"),TEXT("Кошмар")};
    const bool Host=Player->HasAuthority(), Solo=GetNetMode()==NM_Standalone;
    if (!S.Roster)
    {
        DrawRect(FLinearColor(0,0,0,.28f),0,0,W,H);
        Rect(62,37,588,643,Dark);
        Rect(62,37,588,6,Gold);
        Line(TEXT("СЕВЕРОГОРСК-12       /       ТЕЛЕЦЕНТР  № 6"),97,72,1.23f,Gold);
        Line(TEXT("Доброй ночи, дети"),94,110,3.12f,Milk);
        Line(TEXT("01     ПЕРЕДАЧА СКОРО НАЧНЁТСЯ"),98,177,1.32f,Grey);
        int Taken=0,Count=0;
        for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It) { ++Count; Taken+=It->Ready ? 1 : 0; }
        for (int I=0;I<4;I++)
        {
            const int Y=230+68*I;
            ADobroiPlayer* Who=nullptr;
            for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It) if (It->Seat==I) Who=*It;
            const bool Mine=I==HId;
            Rect(96,Y,519,61,Mine ? Milk : Card);
            Rect(96,Y,6,61,Mine ? Rust : Who ? Gold : Teal);
            Line(FString::FromInt(I+1),120,Y+11,2.1f,Mine ? Rust : Gold);
            for (int K=0;K<6;++K) Rect(154,Y+4+9*K,1,5,Mine ? Rust : Grey);
            Line(Names[I],174,Y+7,1.48f,Mine ? Ink : Milk);
            Line(Jobs[I],175,Y+34,1.f,Mine ? Rust : Grey);
            const FString State=!Who ? TEXT("Свободно") : Who->Ready ? (Mine ? TEXT("Вы готовы") : TEXT("Готово")) :
                Mine ? TEXT("Ваш выбор") : TEXT("Занято");
            Line(State,491,Y+20,1.18f,Mine ? Ink : Who ? Gold : Grey);
        }
        Line(FString(Host ? TEXT("C    Сложность     ") : TEXT("Сложность     "))+Levels[S.Level],97,528,1.24f,Gold);
        if (!Solo) Line(FString::Printf(TEXT("Готовы   %d / %d"),Taken,Count),485,528,1.16f,Teal);
        Line(Solo ? TEXT("1 – 4    Выбрать героя       Enter    Новая игра") :
            TEXT("1 – 4    Выбрать героя       Enter    Готовность"),97,581,1.32f,Milk);
        Line(Solo ? TEXT("F9    Загрузить точку этого героя") : Host ?
            TEXT("Пробел    Начать         F9    Продолжить") : TEXT("Игру начинает ведущий"),97,620,1.17f,Teal);
        Rect(907,589,302,70,Dark);
        Line(TEXT("17 НОЯБРЯ 1989     /     20:30"),924,602,1.3f,Milk);
        Line(TEXT("Западная проходная"),924,629,1.1f,Gold);
        if (Player->MessageUntil>GetWorld()->GetTimeSeconds()) Strip(Player->Message,694,Gold);
        else if (P->NoticeUntil>T) Strip(P->Notice,694,Gold);
        return true;
    }
    if (HId<0 || P->Waiting)
    {
        Strip(TEXT("Ожидаем возвращения участника на его место"),339,Milk);
        return true;
    }
    auto Letter=[&](float Y)
    {
        Line(TEXT("«17 ноября. К половине девятого вечера."),338,Y,1.59f,Ink);
        Line(TEXT("Западная проходная. Я буду в аппаратной"),338,Y+36,1.59f,Ink);
        Line(TEXT("у шестой камеры. Если я не выйду,"),338,Y+72,1.59f,Ink);
        Line(TEXT("подойдите туда сами."),338,Y+108,1.59f,Ink);
        Line(TEXT("Николай Андреевич Крылов»"),540,Y+158,1.48f,Rust);
    };
    if (T<P->IntroEnd)
    {
        const float A=40-(P->IntroEnd-T);
        DrawRect(FLinearColor(0,0,0,A<6 ? 1.f : A<34 ? .63f : .13f),0,0,W,H);
        if (A<6) Strip(TEXT("[Дождь стучит по железному козырьку. Шелест мокрой бумаги.]"),549,Grey);
        else if (A<34)
        {
            if (A>=15)
            {
                Rect(285,250,710,300,Milk);
                Rect(285,258,710,3,Rust);
                Letter(302);
            }
            float Y=A<15 ? 249 : 96;
            Rect(381,Y,518,166,Teal);
            Rect(392,Y+11,496,144,Ink);
            Rect(394,Y+13,492,140,Teal);
            Line(TEXT("РАЗОВЫЙ ПРОПУСК     /     ТЕЛЕЦЕНТР  № 6"),424,Y+29,1.23f,Ink);
            Line(Names[HId],421,Y+62,2.19f,Ink);
            Line(TEXT("17.11.89          ЗАПАДНАЯ ПРОХОДНАЯ"),424,Y+119,1.1f,Rust);
            if (A>=27) Strip(TEXT("Глава 1     /     Передача скоро начнётся"),594,Milk);
        }
        else Strip(TEXT("Найти Крылова в аппаратной у шестой камеры"),530,Milk);
        Strip((P->Votes&(1<<HId)) ? TEXT("Ожидаем остальных") : TEXT("Пробел    Пропустить вступление"),653,Gold);
        return true;
    }
    if (Player->Panel==1 || Player->Panel==2)
    {
        const bool Journal=Player->Panel==2;
        Rect(271,53,738,592,Dark);
        Rect(287,69,706,558,Milk);
        Rect(316,156,648,2,Rust);
        Line(Journal ? TEXT("Записи") : TEXT("Карманы"),321,99,2.3f,Ink);
        Line(Names[HId],687,112,1.48f,Rust);
        if (Journal)
        {
            Letter(187);
            if (Player->Notes&1)
            {
                Line(TEXT("ОБОРОТ ВЫРЕЗКИ"),327,390,1.19f,Rust);
                Line(TEXT("Михаил Соколов       21.05.84        Тамара Морозова    03.10.85"),327,422,1.33f,Ink);
                Line(TEXT("Семён Лапин             11.01.87        Павел Белов             26.08.88"),327,456,1.33f,Ink);
            }
            if (Player->Notes&2) Line(TEXT("Миш… ты не уходи, ладно?"),327,499,1.36f,Rust);
            if (Player->Notes&4) Line(TEXT("Я ведь сама это написала…"),327,499,1.36f,Rust);
            const TCHAR* Objective=S.Glass && T>=P->ReadyAt ? TEXT("Показать Крылову конец дорожки через камеру № 6") :
                S.Entered ? TEXT("Пройти через редакцию к стеклу аппаратной № 6") : TEXT("Найти Крылова у шестой камеры");
            Line(Objective,326,560,1.31f,Ink);
        }
        else
        {
            const TCHAR* Items[]={TEXT("Фотография и часы"),TEXT("Записная книжка"),TEXT("Удостоверение"),TEXT("Коробка плёнки")};
            Line(Items[HId],327,196,1.7f,Rust);
            Line((S.Pass&(1<<HId)) ? TEXT("Пропуск предъявлен") : TEXT("Разовый пропуск"),327,248,1.49f,Ink);
            Line(TEXT("Поясная рация    /    голосовая связь недоступна"),327,299,1.39f,Ink);
            Line(Player->Charge<=0 ? TEXT("Фонарь разряжен") : Player->Charge<S.Capacity()/6 ? TEXT("Свет ослаб") :
                Player->LightOn ? TEXT("Нагрудный фонарь включён") : TEXT("Нагрудный фонарь выключен"),327,350,1.39f,Ink);
            Line(S.Cell==HId ? TEXT("Запасная батарейка      B    Заменить") : TEXT("Запасных батареек нет"),327,402,1.39f,Ink);
            Line(TEXT("Руки свободны"),327,510,1.26f,Rust);
        }
        Strip(Journal ? TEXT("J    Закрыть записи") : TEXT("Tab    Закрыть карманы"),667,Milk);
        return true;
    }
    if (Player->Panel==3)
    {
        Strip(TEXT("1   Стой      2   Иди      3   Жди      4   Помоги      5   Готов      Esc   Отмена"),621,Milk);
        return true;
    }
    if (P->Operator==Player || P->AtDoor(Player) || (P->AtDesk(Player) && T>=P->ReadyAt) || P->ChapterUntil>T) return false;
    const FVector X=Player->GetActorLocation();
    auto Sign=[&](FVector Where,const TCHAR* Text,float Reach)
    {
        if ((Where-X).Size()>Reach || FVector::DotProduct(Player->GetBaseAimRotation().Vector(),(Where-X).GetSafeNormal())<.71) return;
        const auto Q=Project(Where);
        if (Q.Z<=0 || Q.X<170*U || Q.X>W-170*U || Q.Y<50*U || Q.Y>H-125*U) return;
        float A=0,B=0;
        GetTextSize(Text,A,B,Font,1.14f*U);
        DrawRect(Ink,Q.X-A/2-10*U,Q.Y-6*U,A+20*U,B+12*U);
        DrawText(Text,Milk,Q.X-A/2,Q.Y,Font,1.14f*U);
    };
    if (X.X<0)
    {
        Sign({-25,2870,231},TEXT("ПРОПУСКА"),760);
        if (S.Rang && !S.Knocked && !S.Sealed) Sign({-25,3535,170},TEXT("СТЕНА"),524);
        if (S.Pass&(1<<HId)) Sign({0,3175,216},TEXT("ВХОД"),850);
    }
    if (X.X>0 && X.X<600) Sign({600,3175,256},TEXT("ПРОХОДНАЯ"),700);
    if (X.X>600 && X.X<1800)
    {
        Sign({1785,3150,242},TEXT("РЕДАКЦИЯ    /    К АППАРАТНОЙ № 6"),1270);
        Sign({1600,3592,178},TEXT("АППАРАТНАЯ № 6    →"),650);
    }
    if (X.Y>3700 && X.X<2200 && X.X>1550 && T-P->FoyerAt>=19) Sign({2000,4160,275},TEXT("СТУДИЯ"),590);
    if (X.X>=1800 && X.X<3000 && X.Y<3900)
    {
        Sign({2215,3805,119},TEXT("ПОДШИВКА"),540);
        Sign({2520,3870,206},S.Paper ? TEXT("ВЫРЕЗКА") : TEXT("15 ЛЕТ ДОБРЫХ СНОВ"),940);
        Sign({2996,3150,239},TEXT("АППАРАТНАЯ № 6"),1260);
    }
    if (X.X>=3000 && X.Y>3000)
    {
        if (!S.Glass) Sign({4070,3098,236},TEXT("АППАРАТНАЯ № 6"),1370);
        if (S.Glass && T>=P->ReadyAt) Sign({3550,3360,163},TEXT("ПОСТ № 6"),890);
    }
    FString Message;
    const float Ring=T-P->RingAt, Mem=T-P->MemoryAt, Foyer=T-P->FoyerAt, Glass=T-P->GlassAt;
    if (Ring<5) Message=Ring<1.3f ? TEXT("[Телефон звонит один раз]") : Ring<3.6f ? TEXT("[Справа три удара в стену]") : TEXT("…");
    if (Mem<12)
    {
        if (HId==0) Message=Mem<2 ? TEXT("Маленький Виктор    /    Миш, ты спишь?") :
            Mem<4 ? TEXT("Молодой Михаил    /    Нет ещё.") : Mem<7 ? TEXT("Маленький Виктор    /    А ты не уходи, ладно?") :
            Mem<10 ? TEXT("Молодой Михаил    /    Куда я уйду, дурень? Я за стенкой.") : TEXT("Виктор    /    Я здесь, Миш.");
        else if (Mem<5) Message=TEXT("[За стеной идут часы]");
    }
    if (Foyer<24 && (S.Entered&(1<<HId)))
        Message=Foyer<6 ? TEXT("Анна, архив    /    А теперь, ребята, устраивайтесь поудобнее.") :
            Foyer<15 ? TEXT("Крылов    /    Если вы меня слышите… Не входите в студию. Повторяю, не входите…") :
            Foyer<19 ? TEXT("[Хрип из четвёртого динамика]") : TEXT("[Щёлкает реле над дверью студии]");
    if (Glass<32)
        Message=Glass<8 ? TEXT("Крылов    /    Стойте! Дальше не подходите!") :
            Glass<14 ? TEXT("[Крылов кладёт трубку]") : Glass<19 ? TEXT("Крылов    /    Вы через проходную шли?") :
            Glass<23 ? TEXT("Крылов    /    Она уже горела?") : TEXT("Крылов    /    У окна есть пост. Включите шестую. Я отсюда не вижу, кто у двери.");
    if (!Message.IsEmpty()) Strip(Message,552,Milk);
    if (X.X<0 && T-P->IntroEnd<20) Line(TEXT("17 ноября 1989     /     20:30"),44,37,1.35f,Milk);
    if (X.X<600 && !S.Sealed && T-P->IntroEnd<45) Strip(TEXT("WASD   Движение      E   Действие      F   Фонарь      Tab   Карманы      J   Записи"),685,Grey);
    if (Player->MessageUntil>GetWorld()->GetTimeSeconds() || T<P->NoticeUntil) Feedback();
    else if (P->IsWriting()) Strip(TEXT("Идёт запись точки…"),642,Teal);
    else Strip(P->Context(Player),626,Gold);
    return true;
}
