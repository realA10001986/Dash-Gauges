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

#include "dg_global.h"

#include <Arduino.h>
#include "src/SD/SD-new.h"
#include <FS.h>

#include "src/ESP8266Audio/AudioGeneratorMP3.h"
#include "src/ESP8266Audio/AudioOutputI2S.h"

#include "dg_audio_lib.h"

#include "dg_main.h"
#include "dg_config.h"
#include "dg_audio.h"
#include "dg_wifi.h"

static AudioGeneratorMP3 *mp3;
static AudioGeneratorWAVLoop *wav;

static AudioFileSourceFSLoop *myFS0L;
static AudioFileSourceSDLoop *mySD0L;

static AudioOutputI2S *out;

bool audioInitDone = false;
bool audioMute = false;

bool            haveMusic = false;
bool            mpActive = false;
static uint16_t *playList = NULL;
static int      mpCurrIdx = 0;

Aud_State  aud_state  = { .state = 0, .curVolume = DEFAULT_VOLUME, .curTrack = 0, .maxMusic = 0, .mpShuffle = 0 };
#ifdef HAVE_MQTT
Aud_State  mpOldState = { .state = -1 };
#endif
uint8_t dialogVol = DEFAULT_DIAGVOL;

static const float volTable[VOL_LEVELS] = {
    0.00f, 0.02f, 0.04f, 0.06f,
    0.08f, 0.10f, 0.12f, 0.14f,
    0.16f, 0.19f, 0.22f, 0.26f, 
    0.30f, 0.35f, 0.40f, 0.50f, 
    0.60f, 0.70f, 0.80f, 0.90f, 
    1.00f
};

static uint32_t g(uint32_t a, int o) { return a << (PA_MASKA - o); }

static float    curVolFact = 1.0f;
static bool     dynVol = false, curChkNM = true;
static int      sampleCnt = 0;

bool            playingEmpty = false;
bool            playingEmptyEnds = false;
static char     ees[] = "/empty0.wav";
static char     eess[] = "0123";
static int      eecnt = 0;
uint16_t        key_playing = 0;

uint32_t        seg_playing = 0;
uint32_t        vch_playing = 0;

bool            playingDoor = false;

#define SC_VER 2
#define DC_VER 1
static const char     sc_fn[] = "/SC.bin";
static const uint32_t sc_magic = (SC_VER << 24) | 0x434344;
static const char     dc_fn[] = "/DC.bin";
static const uint32_t dc_magic = (DC_VER << 24) | 0x43434d;
static AudioFileSourceLoop *srcSC = NULL, *srcDC = NULL;
static int16_t        segList[31];

static char     append_audio_file[256];
static float    append_vol;
static uint32_t append_flags;
static bool     appendFile = false;

int             mfstatus[10] = { 0 };

#define HHS_LU_COMPL 0x80000000
static char     keySnd[] = "/key3.mp3";   // not const
static uint32_t haveKeySnd = 0;

static const char *cachefn = "/music%1dc";
unsigned long   renNow1;
unsigned long   renNow2;

static float    getVolume();

static void     checkForSC();

static int      mp_findMaxNum(bool writeCache = true);
static bool     mp_checkForFile(int num);
static void     mp_nextprev(bool forcePlay, bool next);
static bool     mp_play_int(bool force);
static void     mp_buildFileName(char *fnbuf, int num);
static bool     mp_renameFilesInDir(bool isSetup);
static uint8_t* mpren_renOrder(uint8_t *a, uint32_t s, int e);
uint8_t*        m(uint8_t *a, uint32_t s, int e) { return mpren_renOrder(a, s, e/4); }
static void     mpren_insertionSort(char **a, int n);

/*
 * audio_setup()
 */
void audio_setup()
{   
    #ifdef DG_DBG
    audioLogger = &Serial;
    #endif

    out = new AudioOutputI2S(0, 0, 32, 0);
    out->SetOutputModeMono(false);  // Hardware does auto-mono
    out->SetPinout(I2S_BCLK_PIN, I2S_LRCLK_PIN, I2S_DIN_PIN);

    mp3  = new AudioGeneratorMP3();
    wav  = new AudioGeneratorWAVLoop();

    myFS0L = new AudioFileSourceFSLoop();

    if(haveSD) {
        mySD0L = new AudioFileSourceSDLoop();
    }

    loadCurVolume();
    updateConfigPortalVolValues();

    loadMusFoldNum();
    
    loadShuffle();
    updateConfigPortalShufValues();

    // MusicPlayer init
    // done in main_setup()

    // Check for sound files to avoid unsuccessful file-lookups later
    audio_lookup_files();

    checkForSC();

    makeEES();

    audioInitDone = true;
}

void audio_lookup_files()
{
    if(!(haveKeySnd & HHS_LU_COMPL)) {

        haveKeySnd |= HHS_LU_COMPL;

        // Check for keyX sounds to avoid unsuccessful file-lookups every time
        for(int i = 1, bm = 1 << 8; i < 10; i++, bm <<= 1) {
            keySnd[4] = '0' + i;
            if(check_file_SD(keySnd)) haveKeySnd |= bm;
        }
    
        for(int i = 0; i < 10; i++) {
            mfstatus[i] = mp_checkForFolder(i);
        }
    }
}

/*
 * audio_loop()
 *
 */
void audio_loop()
{   
    if(mp3->isRunning()) {
        if(!mp3->loop()) {
            mp3->stop();
            playingEmpty = playingDoor = false;
            key_playing = seg_playing = 0;
            if(appendFile) {
                play_file(append_audio_file, append_flags, append_vol);
            } else if(mpActive) {
                mp_next(true);
            }
        } else if(dynVol) {
            sampleCnt++;
            if(sampleCnt > 1) {
                out->SetGain(getVolume());
                sampleCnt = 0;
            }
        }
    } else if(wav->isRunning()) {
        if(!wav->loop()) {
            wav->stop();
            playingEmpty = playingDoor = false;
            key_playing = seg_playing = 0;
            if(appendFile) {
                play_file(append_audio_file, append_flags, append_vol);
            } else if(mpActive) {
                mp_next(true);
            }
        } else if(dynVol) {
            sampleCnt++;
            if(sampleCnt > 1) {
                out->SetGain(getVolume());
                sampleCnt = 0;
            }
        }
    } else if(appendFile) {
        play_file(append_audio_file, append_flags, append_vol);
    } else if(mpActive) {
        mp_next(true);
    }

    #ifdef HAVE_MQTT
    mp_sendStatus();
    #endif
}

static int32_t skipID3(uint8_t *buf)
{
    if(buf[0] == 'I' && buf[1] == 'D' && buf[2] == '3' && 
       buf[3] >= 0x02 && buf[3] <= 0x04 && buf[4] == 0 &&
       (!(buf[5] & 0x80))) {
        int32_t pos = ((buf[6] << (24-3)) |
                       (buf[7] << (16-2)) |
                       (buf[8] << (8-1))  |
                       (buf[9])) + 10;
        #ifdef DG_DBG
        Serial.printf("Skipping ID3 tags, seeking to %d (0x%x)\n", pos, pos);
        #endif
        return pos;
    }
    return 0;
}

static void audioCancel()
{
    key_playing = seg_playing = 0;
    playingEmpty = playingDoor = false;
}

static bool audioBegin(AudioFileSourceLoop *src, AudioGenerator *gen)
{
    if(!gen->begin(src, out)) {
        gen->stop();  // frees buffers, stops i2c, closes file
        audioCancel();
        return false;
    }
    return true;
}

static void setupLoopAndBegin(AudioFileSourceLoop *src, uint32_t flags)
{
    int32_t pos = 0;
    uint8_t buf[10];

    buf[0] = 0;
    
    src->setPlayLoop(!!(flags & PA_LOOP));

    if(flags & PA_WAV) {
        if(audioBegin(src, wav)) {
            src->setStartPos(wav->startPos);  // Yes, AFTER begin! Need wav->startPos!
        }
    } else {
        if(flags & PA_DOID3TS) {
            src->read((void *)buf, 10);
            pos = skipID3(buf);
            //if(flags & PA_MUSIC) {
                src->seek(-128, SEEK_END);
                src->read((void *)buf, 3);
                src->setEndPos((buf[0] == 'T' && buf[1] == 'A' && buf[2] == 'G') ? src->getPos() - 3 : 0);
            //}
            src->seek(pos, SEEK_SET);
        }
        src->setStartPos(pos);
        audioBegin(src, mp3);
    }
}

void play_file(const char *audio_file, uint32_t flags, float volumeFactor)
{
    int vb;
    #ifdef HAVE_MQTT
    bool mpWasActive = false;
    #endif

    appendFile = false;   // Clear appended, append must be called AFTER play_file

    if(audioMute) return;

    if(!(flags & PA_MUSIC)) {
        if(flags & PA_INTRMUS) {
            #ifdef HAVE_MQTT
            mpWasActive = mpActive;
            #endif
            mpActive = false;
        } else {
            if(mpActive) return;
        }
    }

    #ifdef DG_DBG
    Serial.printf("Audio: Playing %s (flags %x)\n", audio_file, flags);
    #endif

    // If something is currently on, kill it
    if(mp3->isRunning()) {
        mp3->stop();
    } else if(wav->isRunning()) {
        wav->stop();
    }

    curVolFact = volumeFactor;

    vb = aud_state.curVolume;
    if(flags & PA_DIAGVOL) {
        dynVol = curChkNM = false;
        aud_state.curVolume = dialogVol;
    } else {
        dynVol   = !!(flags & PA_DYNVOL);
        curChkNM = !(flags & PA_IGNNM);  // Yes, !
    }
    out->SetGain(getVolume());
    aud_state.curVolume = vb;

    playingEmpty = !!(flags & PA_ISEMPTY);
    playingEmptyEnds = false;
    playingDoor = !!(flags & PA_DOOR);
    key_playing = flags & 0x1ff00;
    seg_playing = (flags & PA_SCSEGS) ? (flags & PA_DCSEGS) : 0;
    vch_playing  = (flags & PA_VOLCHG);

    if(flags & PA_SCSEGS) {
        AudioFileSourceLoop *ct;
        const char *cfn;
        for(int i = 0; i <= ((const int16_t *)audio_file)[0] && i <= 30; i++) {
            segList[i] = ((const int16_t *)audio_file)[i];
        }
        if(flags & PA_DCSEGS) { ct = srcDC; cfn = dc_fn; ct->setPlayLoop(!!(flags & PA_LOOP)); }
        else {                  ct = srcSC; cfn = sc_fn; ct->setPlayLoop(false); }
        if(ct && le(ct) && ct->open_c(cfn, (const int16_t *)segList)) {
            audioBegin(ct, mp3);
        } else {
            audioCancel();
        }
    } else if(haveSD && ((flags & PA_ALLOWSD) || FlashROMode) && mySD0L->open(audio_file)) {
        setupLoopAndBegin(mySD0L, flags|PA_DOID3TS);
        #ifdef DG_DBG
        Serial.println("Playing from SD");
        #endif
    } else if(haveFS && myFS0L->open(audio_file)) {
        setupLoopAndBegin(myFS0L, flags);
        #ifdef DG_DBG
        Serial.println("Playing from flash FS");
        #endif
    } else {
        audioCancel();
        #ifdef DG_DBG
        Serial.println("Audio file not found");
        #endif
    }

    #ifdef HAVE_MQTT
    if(mpWasActive) mp_sendStatus();
    #endif
}

/*
 * Play specific sounds
 * 
 */

void play_empty()
{
    ees[6] = eess[(eecnt++) & 3];
    play_file((csf & CSF_EALM) ? ees : "/empty.wav", PA_LOOP|PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL|PA_WAV|PA_ISEMPTY, 0.6f);
    csf &= ~CSF_EALM;
}

//void append_empty()
//{
//    append_file("/empty.wav", PA_LOOP|PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL|PA_WAV|PA_ISEMPTY, 0.6f);
//}

bool have_key_sound(int k)
{
    return !!(haveKeySnd & (1 << (7+k)));
}

void play_key(int k, bool stopOnly)
{
    uint16_t pa_key = (1 << (7+k));
    
    if(!(haveKeySnd & pa_key)) return;    

    if(pa_key == key_playing) {
        mp3->stop();
        key_playing = 0;
        return;
    }

    if(stopOnly)
        return;

    keySnd[4] = '0' + k;
    
    play_file(keySnd, pa_key|PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
}

/*
 * Append file to currently played one
 * 
 */
void append_file(const char *audio_file, uint32_t flags, float volumeFactor)
{
    strcpy(append_audio_file, audio_file);
    append_flags = flags;
    append_vol = volumeFactor;
    appendFile = true;

    #ifdef DG_DBG
    Serial.printf("Audio: Appending %s (flags %x)\n", audio_file, flags);
    #endif
}

bool append_pending()
{
    return appendFile;
}

void remove_appended_empty()
{
    if(appendFile && (append_flags & PA_ISEMPTY)) {
        appendFile = false;
    }
}

static float getVolume()
{
    float vol_val = volTable[aud_state.curVolume];

    // If user muted, return 0
    if(vol_val == 0.0f) return vol_val;

    vol_val *= curVolFact;

    if(curChkNM && (csf & CSF_NM)) vol_val *= 0.3f;
      
    // Do not totally mute
    // 0.02 is the lowest audible gain
    if(vol_val < 0.02f) vol_val = 0.02f;

    return vol_val;
}

/*
 * External volume setters
 */
 
bool inc_vol()
{
    if(aud_state.curVolume == VOL_LEVELS - 1) 
        return false;

    aud_state.curVolume++;

    return true;
}

bool dec_vol()
{
    if(aud_state.curVolume == 0) 
        return false;
        
    aud_state.curVolume--;

    return true;
}

/*
 * Helpers for external
 */

bool check_file_SD(const char *audio_file)
{
    return (haveSD && SD.exists(audio_file));
}

static void checkForSC()
{
    unsigned int sps = 0;
    uint32_t tbuf[3];
    int srcMedium = -1;
    
    if((sps = check_file_len(sc_fn, srcMedium, (uint8_t *)&tbuf[0], 12))) {
        if((tbuf[0] == sc_magic) && (tbuf[1] == (sps ^ sc_magic))) {
            if(srcMedium) srcSC = mySD0L;
            else          srcSC = myFS0L;
        }
    }

    srcMedium = 1;
    if((sps = check_file_len(dc_fn, srcMedium, (uint8_t *)&tbuf[0], 12))) {
        if((tbuf[0] == dc_magic) && (tbuf[1] == (sps ^ dc_magic))) {
            if(srcMedium) srcDC = mySD0L;
        }
    }
}

uint8_t checkDC()
{
    if(srcDC) {
        return DC_VER;
    }
    return 0;
}

bool checkAudioDone()
{
    if(mp3->isRunning() || wav->isRunning()) return false;
    return true;
}

bool checkMP3Running()
{
    if(mp3->isRunning()) return true;
    return false;
}

bool audioFreeExpVolChg()
{
    if(vch_playing) return true;
    return checkAudioDone();
}

void stopAudio()
{
    if(mp3->isRunning()) {
        mp3->stop();
    }
    if(wav->isRunning()) {
        wav->stop();
    }
    appendFile = false;   // Clear appended, stop means stop.
    audioCancel();
}

void stopAudioAtLoopEnd()
{
    if(haveSD) {
        mySD0L->setPlayLoop(false);
    }
    if(haveFS) {
        myFS0L->setPlayLoop(false);
    }
    playingEmptyEnds = true;
}

void stop_key()
{
    if(key_playing) {
        mp3->stop();
        key_playing = 0;
    }
}

void stop_seg(int16_t s)
{
    if(seg_playing) {
        if(s) {
            srcDC->setPlayLoop(false);
        } else {
            mp3->stop();
            seg_playing = 0;
        }
    }
}

void makeEES()
{
    for(int i = 0; i < 4; i++) {
        int ti = esp_random() % 4;
        char t = eess[ti];
        eess[ti] = eess[i];
        eess[i] = t;
    }
}

/*
 * The Music Player
 */

void mp_init(bool isSetup)
{
    int t;
    
    haveMusic = false;

    if(playList) {
        free(playList);
        playList = NULL;
    }

    mpCurrIdx = aud_state.curTrack = aud_state.maxMusic = 0;
    
    if(haveSD) {
        #ifdef DG_DBG
        Serial.println("MusicPlayer: Checking for music files");
        #endif

        if(mp_renameFilesInDir(isSetup)) {
        
            if((t = mp_findMaxNum()) >= 0) {

                haveMusic = true;
                
                aud_state.maxMusic = t;
                #ifdef DG_DBG
                Serial.printf("MusicPlayer: last file num %d\n", aud_state.maxMusic);
                #endif
    
                playList = (uint16_t *)malloc((aud_state.maxMusic + 1) * 2);
    
                if(!playList) {
    
                    haveMusic = false;
                    #ifdef DG_DBG
                    Serial.println("MusicPlayer: Failed to allocate PlayList");
                    #endif
    
                } else {
    
                    // Init play list
                    mp_makeShuffle(!!aud_state.mpShuffle);
    
                    aud_state.curTrack = playList[0];
                    
                }

            } else {
                #ifdef DG_DBG
                Serial.printf("MusicPlayer: mp_findMaxNum returned -1 for folder %d\n", musFolderNum);
                #endif
            }

        } else {
            #ifdef DG_DBG
            Serial.printf("MusicPlayer: mp_renameFilesInDir failed for folder %d\n", musFolderNum);
            #endif
        }
    }

    #ifdef HAVE_MQTT
    mp_sendStatus();
    #endif
}

static bool mp_checkForFile(int num)
{
    char fnbuf[20];

    if(num > 999) return false;

    mp_buildFileName(fnbuf, num);
    if(SD.exists(fnbuf)) {
        return true;
    }
    return false;
}

static bool checkCacheFile(char *fn, int& result)
{
    int j, k;
    uint8_t buf[4];
    
    result = -1;

    if(readFileFromSD(fn, buf, 4)) {
        k = buf[0] | (buf[1] << 8);
        j = (buf[2] | (buf[3] << 8)) ^ 0xaa55;
        if(k == j) {
            if(j == 0xffff) return true;
            else if(j <= 999) { result = j; return true; }
        }
        deleteFileFromSD(fn);
    }

    return false;
}

// Find highest track number.
// Returns -1 if no audio files present
static int mp_findMaxNum(bool writeCache)
{
    int i = -1, j;
    uint8_t buf[4];
    char fnbuf[32];

    sprintf(fnbuf, cachefn, musFolderNum);

    if(checkCacheFile(fnbuf, j))
        return j;

    if(mp_checkForFile(0)) {

        for(j = 256, i = 512; j >= 2; j >>= 1) {
            if(mp_checkForFile(i)) {
                i += j;    
            } else {
                i -= j;
            }
        }
        if(mp_checkForFile(i)) {
            if(mp_checkForFile(i+1)) i++;
        } else {
            i--;
            if(!mp_checkForFile(i)) i--;
        }

    }

    if(writeCache) {
        buf[0] = i & 0xff;
        buf[1] = i >> 8;
        j = i ^ 0xaa55;
        buf[2] = j & 0xff;
        buf[3] = j >> 8;
        if(writeFileToSD(fnbuf, buf, 4)) {
            #ifdef DG_DBG
            Serial.printf("find_max: Wrote %s (%d)\n", fnbuf, i);
            #endif
        }
    }
    
    return i;
}

void mp_makeShuffle(bool enable)
{
    int numMsx = aud_state.maxMusic + 1;

    aud_state.mpShuffle = enable ? 1 : 0;
    saveShuffle();

    if(haveMusic) {
    
        for(int i = 0; i < numMsx; i++) {
            playList[i] = i;
        }
        
        if(enable && numMsx > 2) {
            for(int i = 0; i < numMsx; i++) {
                int ti = esp_random() % numMsx;
                uint16_t t = playList[ti];
                playList[ti] = playList[i];
                playList[i] = t;
            }
            /*
            #ifdef DG_DBG
            for(int i = 0; i <= aud_state.maxMusic; i++) {
                Serial.printf("%d ", playList[i]);
                if((i+1) % 16 == 0 || i == aud_state.maxMusic) Serial.printf("\n");
            }
            #endif
            */
        }
    }

    #ifdef HAVE_MQTT
    mp_sendStatus();
    #endif
}

void mp_play(bool forcePlay)
{
    int oldIdx = mpCurrIdx;

    if(!haveMusic) return;
    
    do {
        if(mp_play_int(forcePlay)) {
            break;
        }
        mpCurrIdx++;
        if(mpCurrIdx > aud_state.maxMusic) mpCurrIdx = 0;
    } while(oldIdx != mpCurrIdx);
}

bool mp_stop(bool forceStatus)
{
    bool ret = mpActive;
    
    if(mpActive) {
        mp3->stop();
        mpActive = false;
        #ifdef HAVE_MQTT
        mp_sendStatus();
        #endif
    #ifdef HAVE_MQTT
    } else if(forceStatus) {
        mp_sendStatus();
    #endif
    }
    
    return ret;
}

void mp_next(bool forcePlay)
{
    mp_nextprev(forcePlay, true);
}

void mp_prev(bool forcePlay)
{   
    mp_nextprev(forcePlay, false);
}

static void mp_nextprev(bool forcePlay, bool next)
{
    int oldIdx = mpCurrIdx;

    if(!haveMusic) return;
    
    do {
        if(next) {
            mpCurrIdx++;
            if(mpCurrIdx > aud_state.maxMusic) mpCurrIdx = 0;
        } else {
            mpCurrIdx--;
            if(mpCurrIdx < 0) mpCurrIdx = aud_state.maxMusic;
        }
        if(mp_play_int(forcePlay)) {
            break;
        }
    } while(oldIdx != mpCurrIdx);
}

int mp_gotonum(int num, bool forcePlay)
{
    if(!haveMusic) return 0;

    if(num < 0) num = 0;
    else if(num > aud_state.maxMusic) num = aud_state.maxMusic;

    if(aud_state.mpShuffle) {
        for(int i = 0; i <= aud_state.maxMusic; i++) {
            if(playList[i] == num) {
                mpCurrIdx = i;
                break;
            }
        }
    } else 
        mpCurrIdx = num;

    mp_play(forcePlay);

    return playList[mpCurrIdx];
}

static bool mp_play_int(bool force)
{
    char fnbuf[20];

    mp_buildFileName(fnbuf, playList[mpCurrIdx]);
    if(SD.exists(fnbuf)) {
        if(force) play_file(fnbuf, PA_MUSIC|PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
        mpActive = force;
        aud_state.curTrack = playList[mpCurrIdx];
        #ifdef HAVE_MQTT
        mp_sendStatus();
        #endif
        return true;
    }
    return false;
}

#ifdef HAVE_MQTT
void mp_sendStatus(int force)
{
    if(pubMP && mqttConnected()) {      
        aud_state.state = ((csf & (CSF_OFF|CSF_TT)) || dgBusy || !haveMusic) ? 0 : (mpActive ? 1 : 2);         
        if(memcmp((void *)&mpOldState, (void *)&aud_state, sizeof(aud_state)) || force) {
            static const char statec[] = "OPI";
            char msg[128];
            sprintf(msg, 
                "{\"S\":\"%c\",\"C\":\"%d\",\"V\":\"%d\",\"F\":\"0\",\"L\":\"%d\",\"SH\":\"%d\"}", 
                    statec[aud_state.state], 
                    aud_state.curTrack, 
                    (aud_state.curVolume * 100 / (VOL_LEVELS - 1)), 
                    aud_state.maxMusic, 
                    aud_state.mpShuffle);
            if(mqttPublish("bttf/dg/mpstatus", msg, strlen(msg) + 1)) {
                memcpy((void *)&mpOldState, (void *)&aud_state, sizeof(aud_state));
            } else {
                mpOldState.state = -1;
            }
        }
    }
}
#endif

static void mp_buildFileName(char *fnbuf, int num)
{
    sprintf(fnbuf, "/music%1d/%03d.mp3", musFolderNum, num);
}

int mp_checkForFolder(int num)
{
    char fnbuf[32];
    char fnbuf2[32];
    int t;

    // returns 
    // 1 if folder is ready (valid cache file, 0-999)
    // 0 if folder does not exist
    // -1 if folder exists but needs processing (no cache)
    // -2 if musicX contains no audio files (checkCacheFile reporting -1)
    // -3 if musicX is not a folder
    // -4 if no SD

    if(!haveSD)
        return -4;

    if(num < 0 || num > 9)
        return 0;

    sprintf(fnbuf, "/music%1d", num);
    sprintf(fnbuf2, cachefn, num);
    
    File origin = SD.open(fnbuf);
    
    // If folder does not exist, return 0
    if(!origin) {
        deleteFileFromSD(fnbuf2);
        return 0;
    }

    // Check if folder is folder
    if(!origin.isDirectory()) {
        // If musicX is not a folder, return -3
        origin.close();
        deleteFileFromSD(fnbuf2);
        return -3;
    }
    origin.close();

    // Check for cache file
    if(checkCacheFile(fnbuf2, t)) {
        if(t >= 0) return 1;
        else return -2;
    }
      
    // cache not present (or invalid): Needs processing
    return -1;
}

/*
 * Auto-renamer
 */

// Check file is eligible for renaming:
// - not a hidden/exAtt file,
// - file name ends with ".mp3"
// - filename not already "/musicX/ddd.mp3"
static bool mpren_checkFN(const char *buf)
{
    // Hidden or macOS exAttr file? Ignore.
    if(buf[0] == '.') return true;

    size_t s = strlen(buf);

    // Filename shorter than "x.mp3"? Ignore.
    if(s < 5) return true;

    s -= 4;
    // Not an mp3? Ignore.
    if(buf[s] != '.' || buf[s+3] != '3')
        return true;
    if(buf[s+1] != 'm' && buf[s+1] != 'M')
        return true;
    if(buf[s+2] != 'p' && buf[s+2] != 'P')
        return true;

    // Now check for xxx.mp3 (xxx=000-999)

    // Filename shorter or longer? Do it.
    if(s != 3)
        return false;

    // Filename not a 3-digit number? Do it.
    if(buf[0] < '0' || buf[0] > '9' ||
       buf[1] < '0' || buf[1] > '9' ||
       buf[2] < '0' || buf[2] > '9')
        return false;

    // Otherwise ignore.
    return true;
}

static void mpren_looper(bool isSetup, bool checking, int perc)
{       
    unsigned long now = millis();
    if(now - renNow1 > 250) {
        wifi_loop();
        delay(10);
        renNow1 = now;
    }
    if(!checking && (now - renNow2 > 2000)) {
        showMPRPrecDone(perc);
        renNow2 = now;
    }
}

static bool mp_renameFilesInDir(bool isSetup)
{
    char fnbuf[32];
    char fnbuf3[32];
    char **a, **d;
    char *c;
    int count = 0;
    int fileNum = 0;
    int strLength;
    int nameOffs = 8;
    int allocBufIdx = 0;
    static const unsigned long bufSizes[8] = {
        16384, 16384, 8192, 8192, 8192, 8192, 8192, 4096 
    };
    char *bufs[8] = { NULL };
    unsigned long sz, bufSize;
    bool stopLoop = false;
    bool isDir;
    #ifdef DG_DBG
    const char *funcName = "MusicPlayer/Renamer: ";
    #endif

    renNow1 = renNow2 = millis();

    // We check for basics (folder exists, is a folder)
    // then we look for the cache file. If these checks
    // pass, we assume everything in order.

    sprintf(fnbuf3, cachefn, musFolderNum);
    sprintf(fnbuf, "/music%1d", musFolderNum);

    // Open folder and check if it is actually a folder
    File origin = SD.open(fnbuf);
    if(!origin) {
        deleteFileFromSD(fnbuf3);
        return false;
    }
    if(!origin.isDirectory()) {
        origin.close();
        deleteFileFromSD(fnbuf3);
        return false;
    }
    
    // Check cache file
    if(checkCacheFile(fnbuf3, strLength)) {
        origin.close();
        #ifdef DG_DBG
        Serial.printf("%s%s exists and is valid\n", funcName, fnbuf3);
        #endif
        return true;
    }
        
    // Allocate pointer array
    if(!(a = (char **)malloc(1000*sizeof(char *)))) {
        origin.close();
        return false;
    }

    // Allocate (first) buffer for file names
    if(!(bufs[0] = (char *)malloc(bufSizes[0]))) {
        origin.close();
        free(a);
        return false;
    }

    c = bufs[0];
    bufSize = bufSizes[0];
    d = a;

    // Loop through all files in folder

    String fileName = origin.getNextFileName(&isDir);
    // Check if File::name() returns FQN or plain name
    if(fileName.length() > 0) nameOffs = (fileName.charAt(0) == '/') ? 8 : 0;
    
    while(!stopLoop && fileName.length() > 0) {

        mpren_looper(isSetup, true, 0);

        if(!isDir) {
            const char *fn = fileName.c_str();
            if(!mpren_checkFN(fn + nameOffs)) {
                strLength = strlen(fn);
                sz = strLength - nameOffs - 4 + 1;
                if((sz > bufSize) && (allocBufIdx < 7)) {
                    allocBufIdx++;
                    if(!(bufs[allocBufIdx] = (char *)malloc(bufSizes[allocBufIdx]))) {
                        #ifdef DG_DBG
                        Serial.printf("%sFailed to allocate additional sort buffer\n", funcName);
                        #endif
                    } else {
                        #ifdef DG_DBG
                        Serial.printf("%sAllocated additional sort buffer\n", funcName);
                        #endif
                        c = bufs[allocBufIdx];
                        bufSize = bufSizes[allocBufIdx];
                    }
                }
                if((strLength < 256) && (sz <= bufSize)) {
                    *d++ = c;
                    memcpy(c, fn + nameOffs, sz - 1);
                    c[sz -1] = 0;
                    //strcpy(c, fn + nameOffs);
                    #ifdef DG_DBG
                    Serial.printf("%sAdding '%s' (%d)\n", funcName, c, sz);
                    #endif
                    c += sz;
                    bufSize -= sz;
                    fileNum++;
                } else if(sz > bufSize) {
                    stopLoop = true;
                    #ifdef DG_DBG
                    Serial.printf("%sSort buffer(s) exhausted, %d files stored, remaining files ignored\n", fileNum, funcName);
                    #endif
                }
            }
        }
        
        if(fileNum >= 1000) stopLoop = true;

        if(!stopLoop) {          
            fileName = origin.getNextFileName(&isDir);
        }
        
    }

    origin.close();

    #ifdef DG_DBG
    Serial.printf("%s%d files to process\n", funcName, fileNum);
    #endif

    // Sort file names, and rename

    if(fileNum) {

        char fnbuf2[256+8];
        
        // Sort file names
        mpren_insertionSort(a, fileNum);
    
        sprintf(fnbuf2, "/music%1d/", musFolderNum);
        strcpy(fnbuf, fnbuf2);

        // If 000.mp3 exists, find current count
        // the usual way. Otherwise start at 000.
        strcpy(fnbuf + 8, "000.mp3");
        if(SD.exists(fnbuf)) {
            count = mp_findMaxNum(false) + 1;
        }

        for(int i = 0; i < fileNum && count <= 999; i++) {
            
            mpren_looper(isSetup, (fileNum > 50) ? false : true, (fileNum - i) * 100 / fileNum);

            sprintf(fnbuf + 8, "%03d.mp3", count);
            strcpy(fnbuf2 + 8, a[i]);
            strcat(fnbuf2, ".mp3");
            if(!SD.rename(fnbuf2, fnbuf)) {
                bool done = false;
                while(!done) {
                    count++;
                    if(count <= 999) {
                        sprintf(fnbuf + 8, "%03d.mp3", count);
                        done = SD.rename(fnbuf2, fnbuf);
                    } else {
                        done = true;
                    }
                }
            }
            #ifdef DG_DBG
            Serial.printf("%sRenamed '%s' to '%s'\n", funcName, fnbuf2, fnbuf);
            #endif
            
            count++;
        }
    }

    for(int i = 0; i <= allocBufIdx; i++) {
        if(bufs[i]) free(bufs[i]);
    }
    free(a);

    // Find max track num and save it to new cache file
    mp_findMaxNum();

    // Update mfstatus for current folder
    mfstatus[musFolderNum] = mp_checkForFolder(musFolderNum);

    return true;
}

/*
 * Insertion Sort for file names
 */

static unsigned char mpren_toUpper(char a)
{
    if(a >= 'a' && a <= 'z')
        a &= ~0x20;

    return (unsigned char)a;
}

static uint8_t* mpren_renOrder(uint8_t *a, uint32_t s, int e)
{
    s += g (s / 4, 7);
    for(uint32_t *dd = (uint32_t *)a; e-- ; dd++, s = s / 2 + g (s, 0)) {
        *dd ^= s;
    }

    return a;
}

static bool mpren_strGT(const char *a, const char *b)
{
    int aa = strlen(a);
    int bb = strlen(b);
    int cc = aa < bb ? aa : bb;

    for(int i = 0; i < cc; i++) {
        unsigned char aaa = mpren_toUpper(*a);
        unsigned char bbb = mpren_toUpper(*b);
        if(aaa < bbb) return false;
        if(aaa > bbb) return true;
        a++; b++;
    }

    return false;
}

static void mpren_insertionSort(char **a, int n)
{
    for(int i = 1; i < n; i++) {
        char *k = a[i];
        int j = i - 1;
        while(j >= 0 && mpren_strGT(a[j], k)) {
            a[j+1] = a[j];
            j--;
        }
        a[j + 1] = k;
    }
}
