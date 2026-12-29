#include "TinyController.h"
#include "InputKeyEventArgs.h"
#include "Misc/ConfigCacheIni.h"

namespace TDControls
{
    constexpr const TCHAR* Section=TEXT("TinyDisaster.Controls");
    const TArray<FKey>& Actions()
    {
        static const TArray<FKey> Keys{EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::LeftShift,EKeys::LeftControl,
            EKeys::SpaceBar,EKeys::LeftAlt,EKeys::V,EKeys::E,EKeys::G,EKeys::F,EKeys::H,EKeys::R,
            EKeys::CapsLock,EKeys::Tab,EKeys::Q,EKeys::X};
        return Keys;
    }
    bool Available(FKey Key)
    {
        if(Actions().Contains(Key))return true;
        if(!Key.IsValid()||Key.IsGamepadKey()||Key.IsAnalog())return false;
        const FString Name=Key.ToString();
        // Keep push-to-talk, quick slots and menu navigation distinct from gameplay.
        return (Name.Len()==1&&Name[0]>='A'&&Name[0]<='Z'&&Key!=EKeys::T&&Key!=EKeys::B)||
            Key==EKeys::MiddleMouseButton||Key==EKeys::RightMouseButton||Key==EKeys::ThumbMouseButton||
            Key==EKeys::ThumbMouseButton2||Key==EKeys::RightShift||Key==EKeys::RightControl||
            Key==EKeys::Insert||Key==EKeys::Home||Key==EKeys::End||Key==EKeys::PageUp||Key==EKeys::PageDown;
    }
}

FKey ATinyController::Binding(FKey Logical) const
{
    if(const FKey* Assigned=Bindings.Find(Logical))return *Assigned;
    return Logical;
}

FString ATinyController::KeyText(FKey Logical) const
{
    const auto K=Binding(Logical);
    if(K==EKeys::SpaceBar)return L(TEXT("Пробел"),TEXT("Space"));
    if(K==EKeys::LeftControl)return TEXT("Ctrl");
    if(K==EKeys::RightControl)return TEXT("R Ctrl");
    if(K==EKeys::LeftShift)return TEXT("Shift");
    if(K==EKeys::RightShift)return TEXT("R Shift");
    if(K==EKeys::LeftAlt)return TEXT("Alt");
    if(K==EKeys::CapsLock)return TEXT("Caps");
    if(K==EKeys::MiddleMouseButton)return TEXT("M3");
    if(K==EKeys::ThumbMouseButton)return TEXT("M4");
    if(K==EKeys::ThumbMouseButton2)return TEXT("M5");
    if(K==EKeys::RightMouseButton)return L(TEXT("ПКМ"),TEXT("RMB"));
    if(K==EKeys::PageDown)return TEXT("PgDn");
    if(K==EKeys::PageUp)return TEXT("PgUp");
    return K.ToString();
}

void ATinyController::LoadControls()
{
    Bindings.Empty();
    TSet<FKey> Occupied;
    for(const FKey& Default:TDControls::Actions())
    {
        FString Name;
        FKey Physical=Default;
        if(GConfig->GetString(TDControls::Section,*Default.ToString(),Name,GGameUserSettingsIni))
            Physical=FKey(*Name);
        if(!TDControls::Available(Physical)||Occupied.Contains(Physical)){Bindings.Empty();return;}
        Occupied.Add(Physical);
        if(Default!=Physical)Bindings.Add(Default,Physical);
    }
}

void ATinyController::SaveControls()
{
    for(const FKey& Default:TDControls::Actions())
        GConfig->SetString(TDControls::Section,*Default.ToString(),*Binding(Default).ToString(),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

bool ATinyController::Reassign(FKey Logical,FKey Physical,bool Save)
{
    if(!TDControls::Actions().Contains(Logical)||!TDControls::Available(Physical))return false;
    if(Binding(Logical)==Physical)return true;
    FlushPressedKeys();
    const FKey Previous=Binding(Logical);
    auto Assign=[&](FKey Action,FKey K)
    {
        if(Action==K)Bindings.Remove(Action);
        else Bindings.Add(Action,K);
    };
    for(const auto& Other:TDControls::Actions())
        if(Binding(Other)==Physical){Assign(Other,Previous);break;}
    Assign(Logical,Physical);
    if(Save)SaveControls();
    return true;
}
void ATinyController::ResetControls(bool Save)
{
    FlushPressedKeys();
    Bindings.Empty();
    if(Save)SaveControls();
}

bool ATinyController::InputKey(const FInputKeyEventArgs& Params)
{
    if(Params.Event!=IE_Axis&&AdminKey(Params.Key,Params.Event))return true;
    // Translate before PlayerInput. Enhanced actions, legacy inventory controls
    // and the held-key ladder checks all consume the same logical key state.
    if(!Bindings.IsEmpty()&&(Screen==0||Screen==4||Screen==5)&&Params.Event!=IE_Axis)
    {
        if(const FKey* Logical=Bindings.FindKey(Params.Key))
        {
            auto Mapped=Params;
            Mapped.Key=*Logical;
            return Super::InputKey(Mapped);
        }
        if(Bindings.Contains(Params.Key))return true;
    }
    return Super::InputKey(Params);
}
