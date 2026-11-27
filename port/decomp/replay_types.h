/* The battle replay's object and the FIELD fields the port reads, from the
 * replay map (docs/research/replay-module.md and include/main/replay_types.h
 * on the decomp branch). ULUS10566 v1.00. MIT licence; see port/README.md. */
#ifndef D012_DECOMP_REPLAY_TYPES_H
#define D012_DECOMP_REPLAY_TYPES_H

/* FIELD, the battle manager: *(0x089D6A10) (G_BATTLE in pad_types.h). */
#define FIELD_FIGHTER0 0x38u     /* Fighter *[2]; a fighter's pad is at its +0x5A0 */
#define FIELD_PHASE 0x48u        /* the replay task runs in phases 2, 3 and 4 */
#define FIELD_MODE 0x4Cu         /* 9 plays a saved replay */
#define FIELD_REPLAY 0x7C8u      /* Replay * (the one object, 0x08B99030) */
#define FIGHTER_PAD 0x5A0u       /* LogicalPad *: the pad the replay records and plays */
#define FIELD_MODE_REPLAY 9

/* The replay object: +0x0000..+0xBDB8 is saved, at file offset 0xE8. */
#define REPLAY_FRAME_TOTAL 0xBDACu /* s32: the recorder's clock, +1 a recorded frame */
#define REPLAY_STATE 0xBDB8u       /* s32: 0 start, 1 recording, 2 playing, 3 and 4 stopped */
#define REPLAY_PLAY_FRAME 0xBDE4u  /* s32: the player's clock, +1 a played frame; a rewind zeroes it */
#define REPLAY_FLAGS 0xBDE8u       /* bit 0: full (no save offered); bit 1: playing with the camera data */
#define REPLAY_FLAG_FULL 1u

#define REPLAY_STATE_START 0
#define REPLAY_STATE_RECORDING 1
#define REPLAY_STATE_PLAYING 2

#endif
