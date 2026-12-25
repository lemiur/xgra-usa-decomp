// player.h -- the players by their number

#ifndef PLAYER_H
#define PLAYER_H

/*
================
PlayerGetPlayer

A player by number, or NULL
================
*/
static inline sPlayer *PlayerGetPlayer(u32 playerNo)
{
    sPlayer *pPlayer;

    if (playerNo >= gPlayerVar.numPlayers) {
        return NULL;
    }
    pPlayer = gPlayerVar.player[playerNo];
    return pPlayer;
}

#endif
