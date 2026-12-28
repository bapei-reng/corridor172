#pragma once

class UObject;
class APlayerController;

namespace ChapterOne
{
    // Enter the next room only after the current room's own exit condition passes.
    void Advance(const UObject* Context, bool bFollower = false);
    void RecoverAtStation(APlayerController* Player);
    void FinishStation(UObject* Context);
    void Restart(const UObject* Context);
}
