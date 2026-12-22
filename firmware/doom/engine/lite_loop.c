/*
 * The game loop for one player: instead of d_loop.c, whose room for the network's tics takes 20 KB. A tic is made
 * and run at once. GPL-2.0-or-later (after Simon Howard's Chocolate Doom).
 */
#include <string.h>

#include "d_event.h"
#include "d_loop.h"
#include "d_ticcmd.h"
#include "i_timer.h"
#include "i_video.h"

int gametic, ticdup = 1;
boolean singletics;             /* a tic a call, whatever the time: to measure and compare */
static loop_interface_t *loop;
static int last;

void D_RegisterLoopCallbacks(loop_interface_t *i) { loop = i; }
void D_StartGameLoop(void) { last = I_GetTime(); }
void D_QuitNetGame(void) {}
void NetUpdate(void) {}
boolean D_InitNetGame(net_connect_data_t *c) { (void)c; return false; }
void D_StartNetGame(net_gamesettings_t *s, netgame_startup_callback_t f)
{
    (void)f;
    s->consoleplayer = 0;
    s->num_players = 1;
    s->new_sync = 0;
    s->extratics = 1;
    s->ticdup = 1;
}

/* What is due by the clock, at least one; what is more than three behind (a level was loaded) is forgotten */
void TryRunTics(void)
{
    int n = 1;

    if (!singletics) {
        int now;

        while ((now = I_GetTime()) == last) I_Sleep(1);
        n = now - last > 3 ? 3 : now - last;
        last = now;
    }
    while (n-- > 0) {
        ticcmd_t cmds[NET_MAXPLAYERS];
        boolean ingame[NET_MAXPLAYERS] = { true };

        memset(cmds, 0, sizeof cmds);
        I_StartTic();
        loop->ProcessEvents();
        loop->RunMenu();
        loop->BuildTiccmd(&cmds[0], gametic);
        loop->RunTic(cmds, ingame);
        gametic++;
    }
}
