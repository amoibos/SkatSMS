#ifndef AI_H
#define AI_H

/* Evaluate AI's maximum safe bid (returns 0 if should pass) */
unsigned int ai_max_bid(unsigned char player);

/* AI decides whether to bid/hold target_bid */
unsigned char ai_accept_bid(unsigned char player, unsigned int target_bid);

/* AI takes Skat (or plays Hand/Ouvert), chooses contract & discards 2 cards */
void ai_handle_skat_and_trump(unsigned char player);

/* Fair Kontra / Re decisions in Kneipe mode (uses ONLY player's own hand) */
unsigned char ai_want_contra(unsigned char player);
unsigned char ai_want_re(unsigned char player);

/* AI selects a legal card index using fair public card memory */
unsigned char ai_choose_play_index(unsigned char player);

#endif
