#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TinyMenu.generated.h"

namespace TDMenu { class SFieldMenu; }

/** Front end, listen lobby and pause sheet. Game state belongs to the player controller. */
UCLASS()
class TINYDISASTER_API UTinyMenu : public UUserWidget
{
    GENERATED_BODY()

public:
    /** Consume Escape on a subpage before the controller resumes the game. */
    bool BackToMain();
#if !UE_BUILD_SHIPPING
    void CheckPage(int32 Page);
#endif

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    TWeakPtr<TDMenu::SFieldMenu> FieldMenu;
};
