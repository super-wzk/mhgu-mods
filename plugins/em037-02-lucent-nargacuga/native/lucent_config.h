#pragma once
#define LC_QUEST_ID 10011400u
#define LC_CHALLENGE_QUEST_ID 10011501u
/* Mixed quests reserved for a later content dependency; never registered here. */
#define LC_FOUR_HUNT_QUEST_ID 10011500u
#define LC_DUAL_QUEST_ID 10011502u
#define LC_QUEST_MATCH(id) ((id)==LC_QUEST_ID||(id)==LC_CHALLENGE_QUEST_ID)
