#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TinyMenu.generated.h"

/** Front end, listen lobby and pause sheet. Game state belongs to the player controller. */
UCLASS()
class TINYDISASTER_API UTinyMenu : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
};
