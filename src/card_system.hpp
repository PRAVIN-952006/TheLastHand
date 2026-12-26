#pragma once
#include "game_state.hpp"

// CONTRACT: card logic. Owner: Card track. Implement in card_system.cpp.
// Effect kinds and their JSON are in examples/ (card_*.json) and src/card.hpp.

// Replaces state.offered with up to `count` DIFFERENT card ids of pool `pool`
// (kPoolWave or kPoolLevelEnd), drawn with state.rng (never std::rand),
// weighted by CardDef::weight, without replacement. Only usable cards are drawn
// (fewer than `count` if need be, possibly none):
//   level_up     a matching tower with level < kTowerLevels exists
//   merge        two towers of a matching type and equal level < kTowerLevels
//   exist change_tower a tower of the `target` type exists (and `to` is a
//   different tower type) buff         a matching tower exists ("all" = any
//   tower) coin_mult    always usable
// Jokers (pool level_end) are always usable, whatever the player already holds.
// A joker the player holds may be offered again, as another copy, and jokers
// may be offered even when all kMaxJokers slots are full (PickCard handles the
// replacement, not OfferCards). A card is usable when all its effects are. The
// same seed and state must give the same offer.
//
//
//
//
//
void OfferCards(GameState &state, const std::string &pool, int count);

// Command (UI): the player picks state.offered[index]. Valid only in WaveReward
// or LevelReward, with pending and pendingJoker inactive and a valid index.
// Applies the instant effects (ApplyEffect) in order. If an effect needs the
// player to choose towers (level_up: 1, change_tower: 1, merge: 2), it stops
// there and sets state.pending; the rest of the card continues after
// ChooseTower. When nothing is pending: FinishReward(state). There is no skip,
// reroll or cancel.
// Jokers (pool level_end): every pick is a new copy, even if the joker is
// already held.
//   * state.jokers.size() < kMaxJokers: add HeldJoker{id, 0} to state.jokers. A
//   passive joker (no
//     trigger) also applies its effects now (ApplyEffect). A triggered joker
//     applies nothing yet.
//   * all kMaxJokers slots are full: nothing happens yet. The card id waits in
//   state.pendingJoker
//     until the player chooses a joker to replace (ReplaceJoker).
// Wave cards: when a card is fully resolved (here when nothing is pending, or
// in ChooseTower when the last tower is chosen), call FireJokers(state,
// {JokerEvent::CardPlayed, &card}) and then FinishReward(state). Picking a
// joker does not fire CardPlayed.
//
//
//
//
//
bool PickCard(GameState &state, int index);

// Command (UI): while state.pendingJoker is set, the player picks which held
// joker to replace
// (`jokerIndex` is an index into state.jokers). Valid only in LevelReward with
// a pending joker and a valid index. Takes that one copy away: the effects of a
// passive joker are undone with RevertEffect, and a triggered joker has nothing
// to undo. Then adds the new joker the same way PickCard would (a passive
// joker's effects are applied), puts HeldJoker{id, 0} in the old joker's place,
// clears pendingJoker and calls FinishReward(state). Returns false and changes
// nothing if the move is not allowed.
//
//
//

bool ReplaceJoker(GameState &state, int jokerIndex);

// Command (UI): supplies a tower for state.pending. Valid only when pending is
// active and CanChooseTower is true. Adds the slot; when the effect has all its
// towers, applies it (LevelUpTower / MergeTowers / ChangeTowerType in
// tower_system.hpp) and continues with the card's remaining effects. Returns
//
//
//
//
// false and changes nothing if not allowed.
bool ChooseTower(GameState &state, int slot);

// True if `slot` is an acceptable next choice for state.pending (right tower
// type, can still be levelled, forms a valid merge pair with an already chosen
// tower...). The UI uses it to highlight.
bool CanChooseTower(const GameState &state, int slot);

// Applies one instant effect (no phase checks):
//   buff        multiply the stat by effect.value: target "all" -> globalMods,
//   otherwise
//               typeMods[target]. Buffs stack by multiplying.
//   coin_mult   state.coinMult *= effect.value
// level_up, merge and change_tower are not instant (they need towers): see
// ChooseTower.
//
//
//
//
//
void ApplyEffect(GameState &state, const Effect &effect);

// Undoes one instant effect (the inverse of ApplyEffect). Used only by
// ReplaceJoker:
//   buff        divide the stat by effect.value (globalMods for "all", else
//   typeMods[target]) coin_mult   state.coinMult /= effect.value
//
//
//
void RevertEffect(GameState &state, const Effect &effect);

// The joker part of PickCard (pool level_end). PickCard has already checked the
// move. Every pick is a new copy, even if the joker is already held.
//   * state.jokers.size() < kMaxJokers: add HeldJoker{id, 0} to state.jokers. A
//   passive joker (no
//     trigger) also applies its effects now (ApplyEffect). A triggered joker
//     applies nothing yet. Then FinishReward(state).
//   * all kMaxJokers slots are full: nothing happens yet. The card id waits in
//   state.pendingJoker
//     until the player chooses a joker to replace (ReplaceJoker).
// Picking a joker does not fire CardPlayed. Always returns true.
//
//
//
//
bool PickJoker(GameState &state, const CardDef &card);
