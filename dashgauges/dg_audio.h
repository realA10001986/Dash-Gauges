/*
 * -------------------------------------------------------------------
 * Dash Gauges Panel
 * (C) 2023-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Dash-Gauges
 * https://dg.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * Sound handling
 *
 * -------------------------------------------------------------------
 * License: Modified MIT NON-AI
 * 
 * Permission is hereby granted, free of charge, to any person or entity
 * obtaining copy of this software and associated documentation files 
 * (the "Software"), to deal in the Software without restriction, including 
 * without limitation the rights to use, copy, modify, merge, publish, 
 * distribute, sublicense, and/or sell copies of the Software, and to 
 * permit persons to whom the Software is furnished to do so, subject to 
 * the following conditions:
 *
 * 1. The above copyright notice and this permission notice in its entirety 
 *    shall be included in all copies or substantial portions of the Software.
 *
 * 2. Links inside the Software pointing to the original source must not be
 *    changed or removed.
 *
 * 3. The Software and any modifications made to it may not be used for the
 *    purpose of training or improving machine learning algorithms, including
 *    but not limited to artificial intelligence, natural language processing, 
 *    or data mining. This condition applies to any derivatives, modifications, 
 *    or updates based on the Software code. Any usage of the Software in an 
 *    AI-training dataset is considered a breach of this License.
 *
 * 4. The Software may not be included in any dataset used for training or
 *    improving machine learning algorithms, including but not limited to 
 *    artificial intelligence, natural language processing, or data mining.
 *
 * 5. Any person or organization found to be in violation of these restrictions
 *    will be subject to legal action and may be held liable for any damages
 *    resulting from such use.
 * 
 * 6. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 *    OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF 
 *    MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. 
 *    IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY 
 *    CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, 
 *    TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE 
 *    SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#ifndef _DG_AUDIO_H
#define _DG_AUDIO_H

#define DEFAULT_VOLUME   8
#define DEFAULT_DIAGVOL 15
#define VOL_LEVELS 21

#define PA_LOOP    0x000001
#define PA_INTRMUS 0x000002
#define PA_ALLOWSD 0x000004
#define PA_DCSEGS  PA_ALLOWSD
#define PA_DYNVOL  0x000008
#define PA_ISEMPTY 0x000010
#define PA_WAV     0x000020
#define PA_DOOR    0x000040
#define PA_MUSIC   0x000080
//                 0x01ff00 taken
#define PA_SCSEGS  0x020000
#define PA_DOID3TS 0x040000
#define PA_IGNNM   0x080000
#define PA_DIAGVOL 0x100000
#define PA_VOLCHG  0x200000
#define PA_MASKA   (PA_LOOP|PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL|PA_ISEMPTY)

void audio_setup();
void audio_lookup_files();

void audio_loop();

void play_file(const char *audio_file, uint32_t flags, float volumeFactor = 1.0f);
void append_file(const char *audio_file, uint32_t flags, float volumeFactor = 1.0f);

void play_empty();
//void append_empty();
void remove_appended_empty();
bool have_key_sound(int k);
void play_key(int k, bool stopOnly = false);

bool check_file_SD(const char *audio_file);
uint8_t checkDC();
bool checkAudioDone();
bool checkMP3Running();
bool audioFreeExpVolChg();
void stopAudio();
void stopAudioAtLoopEnd();
void stop_key();
void stop_seg(int16_t s);
bool append_pending();

void makeEES();

bool inc_vol();
bool dec_vol();

void     mp_init(bool isSetup);
void     mp_play(bool forcePlay = true);
bool     mp_stop(bool forceStatus = false);
void     mp_next(bool forcePlay = false);
void     mp_prev(bool forcePlay = false);
int      mp_gotonum(int num, bool force = false);
void     mp_makeShuffle(bool enable);
int      mp_checkForFolder(int num);
uint8_t* m(uint8_t *a, uint32_t s, int e);
#ifdef HAVE_MQTT
void     mp_sendStatus(int force = 0);
#endif

typedef struct {
  int state;
  int curVolume;
  int curTrack;
  int maxMusic;
  int mpShuffle;
} Aud_State;
extern Aud_State aud_state;
extern uint8_t dialogVol;

extern bool audioInitDone;
extern bool audioMute;

extern bool haveMusic;
extern bool mpActive;

extern int  mfstatus[];

extern bool playingEmpty;
extern bool playingEmptyEnds;

extern bool playingDoor;

#endif
