#include "TinyMode.h"
#include "TinyBot.h"
#include "TinyCharacter.h"
#include "GameFramework/PlayerState.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "Engine/World.h"

// One copyable invite. The address routes the connection; the random ticket
// stays on the authority until a local host explicitly copies the invitation.
FString ATinyMode::Invitation() const
{
    if(Ticket.IsEmpty())return {};
    auto* Sockets=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if(!Sockets)return {};
    TArray<TSharedPtr<FInternetAddr>> Addresses;
    Sockets->GetLocalAdapterAddresses(Addresses);
    FString Address;
    for(const auto& Adapter:Addresses)
    {
        if(!Adapter)continue;
        const auto IP=Adapter->ToString(false);
        if(IP.Contains(TEXT(":"))||IP.StartsWith(TEXT("127."))||IP.StartsWith(TEXT("169.254."))||IP==TEXT("0.0.0.0"))continue;
        if(Address.IsEmpty())Address=IP;
        if(IP.StartsWith(TEXT("192.168."))){Address=IP;break;}
    }
    if(Address.IsEmpty())Address=TEXT("127.0.0.1");
    TArray<FString> Bytes;
    Address.ParseIntoArray(Bytes,TEXT("."));
    if(Bytes.Num()!=4)return {};
    FString Code=TEXT("TD-");
    for(const auto& B:Bytes)Code+=FString::Printf(TEXT("%02X"),FCString::Atoi(*B));
    return Code+TEXT("-")+Ticket;
}
FString ATinyMode::DecodeRoom(const FString& Code)
{
    if(Code.Len()!=36||!Code.StartsWith(TEXT("TD-"))||Code[11]!='-')return {};
    for(int I=3;I<36;++I)if(I!=11&&!FChar::IsHexDigit(Code[I]))return {};
    FString Host;
    for(int I=0;I<4;++I)
    {
        int Octet=FCString::Strtoi(*Code.Mid(3+2*I,2),nullptr,16);
        if(!I&&(Octet==0||Octet>=224))return {};
        if(I)Host+=TEXT(".");
        Host+=FString::FromInt(Octet);
    }
    return Host+TEXT(":7777?Invite=")+Code.Mid(12);
}
void ATinyMode::AdjustBots(bool Add)
{
    ATinyState* State=GetGameState<ATinyState>();
    if(!HasAuthority()||!State||!State->bLobby)return;
    if(Add)
    {
        int Index=1;
        while(Seats.FindKey(Index))++Index;
        if(Index>3||Seats.Num()>=4)return;
        auto* Bot=GetWorld()->SpawnActor<ATinyBot>();
        if(!Bot)return;
        Seats.Add(Bot,Index);
        RestartPlayer(Bot);
        if(!Bot->GetPawn()){Seats.Remove(Bot);Bot->Destroy();return;}
        static const TCHAR* Names[]={TEXT("Марк"),TEXT("Лена"),TEXT("Илья"),TEXT("Ася")};
        if(auto* PS=Bot->GetPlayerState<APlayerState>())PS->SetPlayerName(Names[Index]);
    }
    else
    {
        ATinyBot* Removed=nullptr;
        for(const auto& Pair:Seats)
            if(auto* Bot=Cast<ATinyBot>(Pair.Key.Get()))Removed=Bot;
        if(!Removed)return;
        Seats.Remove(Removed);
        if(APawn* Hero=Removed->GetPawn()){Removed->UnPossess();Hero->Destroy();}
        Removed->Destroy();
    }
    State->ForceNetUpdate();
}
