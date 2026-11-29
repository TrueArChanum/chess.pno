
// chess_audio.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#ifndef CHESS_AUDIO_H
#define CHESS_AUDIO_H

#include <stdbool.h>

bool chess_audio_init(void);
void chess_audio_shutdown(void);
void chess_audio_update(void);
void chess_audio_play(const char *name);
void chess_audio_play_music_looping(const char *name);
void chess_audio_stop_music(void);
void chess_audio_stop(void);
void chess_audio_suspend_music(void);
void chess_audio_resume_music(void);

#endif
