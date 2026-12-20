#pragma once
#include "game_state.hpp"

// CONTRACT: jokers that react to events. Owner: Card track. Implement in
// joker_system.cpp.

// What just happened.
struct JokerContext {
  JokerEvent event = JokerEvent::None;
  const CardDef *card =
      nullptr; // CardPlayed: the wave card that was just fully resolved
};

//
// Fires every held joker (state.jokers, in order) whose trigger matches `ctx`.
// Every copy fires on its own, so two copies of a joker do everything twice.
// Passive jokers are never fired here.
//
//
//
//
//   CardPlayed   the joker's filters (trigger.effect, trigger.tower) must match
//   ctx.card. Then it
//                  * applies the played card's instant effects (buff,
//                  coin_mult) again, `retrigger`
//                    more times, with ApplyEffect (level_up, merge and
//                    change_tower are never repeated);
//                  * applies its own `coins` effects.
//                A card matches `trigger.tower` if one of its effects has that
//                tower id as target, or "all" or "any" as target.
//
//
//
//
//
//   WaveStart    its buffs go into waveGlobalMods ("all") or
//   waveTypeMods[target] (multiplied in);
//                its `coins` effects are added to state.coins at once.
//
//
//
//
//
//   WaveCleared  its `coins` effects are added to state.coins at once.
// A `coins` effect adds lround(value) to state.coins.
//
//
//
void FireJokers(GameState &state, const JokerContext &ctx);

// Ends the wave-only buffs: waveGlobalMods = StatMods{}, waveTypeMods cleared.
void ClearWaveMods(GameState &state);
