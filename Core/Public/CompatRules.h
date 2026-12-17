#pragma once

#include <cstdint>

// Pure decisions behind the versioned game paths, shared with the portable test (tools/tests/custombots/run_tests.sh).
// The game code asks the build what its reflection has and passes the answers here; nothing in this header touches
// Unreal types.
namespace FortCompat
{
    // AFortPlayerControllerAthena's quest toast: 12.41 and earlier calls UFortQuestManager::SelfCompletedUpdatedQuest
    // (a manager method that sends the client RPC); 13.40 replaces it with UFortQuestManager::HandleQuestUpdated.
    enum class EQuestToastRoute : uint8_t
    {
        None = 0,
        SelfCompletedUpdatedQuest,
        HandleQuestUpdated
    };

    inline EQuestToastRoute ChooseQuestToastRoute(bool bHasSelfCompleted, bool bHasHandleQuestUpdated)
    {
        if (bHasSelfCompleted)
        {
            return EQuestToastRoute::SelfCompletedUpdatedQuest;
        }
        return bHasHandleQuestUpdated ? EQuestToastRoute::HandleQuestUpdated : EQuestToastRoute::None;
    }

    // ServerGiveCreativeItem: 10.40-12.41 take CreativeItem only; 13.40 adds const FGuid& ItemToRemoveGuid. The old
    // dispatch leaves the third register unset, so its implementation never reads it.
    inline bool ShouldCarryCreativeRemoveGuid(bool bSignatureHasRemoveGuid)
    {
        return bSignatureHasRemoveGuid;
    }

    inline bool ShouldRemoveCreativeItem(bool bSignatureHasRemoveGuid, bool bGuidValid)
    {
        return bSignatureHasRemoveGuid && bGuidValid;
    }

    // ServerSelectMutatorItem: 12.21-12.41 take ItemIndex only; 13.40 adds PayloadData, unset on the older dispatch.
    inline int32_t SelectMutatorPayload(bool bSignatureHasPayload, int32_t PayloadData)
    {
        return bSignatureHasPayload ? PayloadData : 0;
    }

    // CustomBots enabled: the brain owns the decisions, so the base controller's defensive build, opportunistic loot
    // and per-bot status logs stay off (the CustomBots equivalents and the debug switch drive them).
    inline bool ShouldUseBaseDefensiveBuild(bool bCustomBotsEnabled)
    {
        return !bCustomBotsEnabled;
    }

    inline bool ShouldUseBaseOpportunisticLoot(bool bCustomBotsEnabled)
    {
        return !bCustomBotsEnabled;
    }

    inline bool ShouldLogBotStatus(bool bCustomBotsEnabled, bool bDebugLog)
    {
        return !bCustomBotsEnabled || bDebugLog;
    }

    // Native Phoebe bridge: Epic's behavior tree may run only while the bridge does not own the pawn (CustomBots off,
    // or a surplus bot over the limit). A taken-over pawn never runs Epic's tree beside the CustomBots brain.
    inline bool IsEpicNativeBrainAllowed(bool bCustomBotsEnabled, bool bNativeSurplus, bool bNativeTakenOver)
    {
        return !bNativeTakenOver && (!bCustomBotsEnabled || bNativeSurplus);
    }

    // Native Phoebe bridge: once the bridge owns the pawn, Epic's tree never takes it back: warmup, bus, flight,
    // skydive, glide, rift, launch pad, respawn or revive all stay with the CustomBots brain. Only death, the end of
    // the match or enabled: false ends the ownership.
    inline bool BridgeKeepsNativeFlight(bool bNativeTakenOver, bool bSkydivingOrParachute, bool bInAircraft)
    {
        (void)bSkydivingOrParachute;
        (void)bInAircraft;
        return bNativeTakenOver;
    }

    // Native Phoebe bridge: the bot is taken over from the start of the round (warmup, bus, flight), as long as
    // CustomBots is on and the bot is not a surplus one over the limit.
    inline bool ShouldTakeOverNative(bool bCustomBotsEnabled, bool bNativeSurplus)
    {
        return bCustomBotsEnabled && !bNativeSurplus;
    }

    // Native Phoebe bridge: on death the ownership stays held until the match ends or CustomBots is disabled; the
    // next pawn (respawn, revive) is taken over again by the same wrapper without handing anything to Epic.
    inline bool NativeKeepsOwnershipAfterPawnLoss(bool bCustomBotsEnabled)
    {
        return bCustomBotsEnabled;
    }
}
