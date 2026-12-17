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
}
