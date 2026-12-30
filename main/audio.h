#ifndef AUDIO_H
#define AUDIO_H

/* Configure the output peripheral and start the playback task. */
void audio_init(void);

/* Request one chime. Returns immediately; a request made while a chime is
 * still playing is discarded. */
void audio_play_chime(void);

#endif /* AUDIO_H */
