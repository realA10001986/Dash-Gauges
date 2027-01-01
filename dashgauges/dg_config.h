/*
 * -------------------------------------------------------------------
 * Dash Gauges Panel
 * (C) 2023-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Dash-Gauges
 * https://dg.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * File & Config handling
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

#ifndef _DG_SETTINGS_H
#define _DG_SETTINGS_H

void unmount_fs();

unsigned int check_file_len(const char *audio_file, int& srcMedium, uint8_t *tbuf, uint32_t tsz);

void deleteFileFromSD(const char *fn);
bool readFileFromSD(const char *fn, uint8_t *buf, int len);
bool writeFileToSD(const char *fn, uint8_t *buf, int len);

void loadCurVolume();
void storeCurVolume();
void saveCurVolume();

void saveUpdAvail();

void loadUpdVers(int &v, int& r);
void saveUpdVers(int v, int r);

void saveAllSecCP();

void saveCarMode();

void loadMusFoldNum();
void saveMusFoldNum();

void loadShuffle();
void saveShuffle();
void saveAllTerCP();

bool evalBool(char *s);

void clearWiFiCredentials();

void write_settings();

void moveSettings();

bool check_NSPA();
bool check_for_new_sp();
size_t idSpCallback(uint8_t *buf, size_t len);
bool prepare_install_sp();
void do_install_sp();

void read_boot_config();

bool loadIpSettings();
void writeIpSettings();
void deleteIpSettings();

#define MAX_SIM_UPLOADS 16
#define UPL_OPENERR 1
#define UPL_NOSDERR 2
#define UPL_WRERR   3
#define UPL_BADERR  4
#define UPL_MEMERR  5
#define UPL_UNKNOWN 6
#define UPL_DPLBIN  7
#include <FS.h>
bool   openUploadFile(String& fn, File& file, int idx, bool haveAC, int& opType, int& errNo);
extern uint32_t (*t)(uint8_t *, uint32_t, uint32_t);
size_t writeACFile(File& file, uint8_t *buf, size_t len);
void   closeACFile(File& file);
void   removeACFile(int idx);
void   renameUploadFile(int idx);
char   *getUploadFileName(int idx);
int    getUploadFileNameLen(int idx);
void   freeUploadFileNames();

#define MS(s) XMS(s)
#define XMS(s) #s
#define s h

// Default settings

#define DEF_HOSTNAME        "gauges"
#define DEF_WIFI_RETRY      3     // 1-10; Default: 3 retries
#define DEF_AP_CHANNEL      1     // 1-13; 0 = random(1-13)
#define DEF_WIFI_APOFFDELAY 0

#define DEF_AUTO_REFILL     0     // Default auto-refill: 0=Never (1-360 seconds)
#define DEF_AUTO_MUTE       0     // Default audio mute: 0=Never (1-360 seconds)
#define DEF_SS_TIMER        0     // "Screen saver" timeout in minutes; 0=off

#define DEF_L_GAUGE_IDLE    28    // Default "full" percentages of analog gauges
#define DEF_C_GAUGE_IDLE    28
#define DEF_R_GAUGE_IDLE    65
#define DEF_L_GAUGE_EMPTY   0     // Default "empty" percentages of analog gauges
#define DEF_C_GAUGE_EMPTY   0
#define DEF_R_GAUGE_EMPTY   0
#define DEF_DR_PRI          1     // 0: Meter jumps to zero after TT; 1: slowly drain during TT
#define DEF_DR_PPO          1     // 0: Meter jumps to zero after TT; 1: slowly drain during TT
#define DEF_DR_ROE          1     // 0: Meter jumps to zero after TT; 1: slowly drain during TT

#define DEF_TCD_IP          "timecircuits"    // TCD hostname for BTTFN
#define DEF_USE_TCDS        0     // 0: Ignore TCD-provided speed; 1: Use it for ...?
#define DEF_USE_NM          0     // 0: Ignore TCD night mode; 1: Follow TCD night mode
#define DEF_USE_FPO         0     // 0: Ignore TCD fake power; 1: Follow TCD fake power
#define DEF_PLAY_ALM_SND    0     // 1: Play TCD-alarm sound, 0: do not
#define DEF_SUP_ALM         0     // 0: Sound Empty alarm after BTTFB-TT. 1: Suppress until fp-cycle or delay
#define DEF_SEA_DELAY       0     // Delay for suppressed alarm (0=never)

#define DEF_TCD_PRES        0     // 0: No TCD connected, 1: connected via GPIO
#define DEF_NO_ETTO_LEAD    0     // 0: TCD signals TT with ETTO_LEAD lead time; 1 without

#define DEF_CFG_ON_SD       1     // Default: Save secondary settings on SD card
#define DEF_SD_FREQ         0     // SD/SPI frequency: Default 16MHz

#define DEF_DS_PLAY         0     // 0: use door switches, 1: ignore door switches
#define DEF_DS_NC           0     // 0: door switch is NO, 1: door switch is NC
#define DEF_DS_DELAY        0     // door switch sound delay

#define DEF_DS_TTOUT        0     // 0: Door switch pin 2 is door switch, 1: Pin used for TT-out

#define DEF_GAUGE_TYPE      0     // Default gauge type; to protect the hardware, this is zero by default (=NONE)

struct Settings {
    char ssid[34];
    char pass[66];
    char bssid[18];

    char cm_ssid[14]        = "TCD-AP";
    char cm_pass[10];
    char cm_bssid[18];

    char hostName[32]       = DEF_HOSTNAME;
    char wifiConRetries[4]  = MS(DEF_WIFI_RETRY);
    char systemID[8];
    char appw[10];
    char apChnl[4]          = MS(DEF_AP_CHANNEL);
    char wifiAPOffDelay[4]  = MS(DEF_WIFI_APOFFDELAY);
    
    char autoRefill[4]      = MS(DEF_AUTO_REFILL);
    char autoMute[4]        = MS(DEF_AUTO_MUTE);
    char ssTimer[4]         = MS(DEF_SS_TIMER);

    char lIdle[4]           = MS(DEF_L_GAUGE_IDLE);
    char cIdle[4]           = MS(DEF_C_GAUGE_IDLE);
    char rIdle[4]           = MS(DEF_R_GAUGE_IDLE);
    char lEmpty[4]          = MS(DEF_L_GAUGE_EMPTY);
    char cEmpty[4]          = MS(DEF_C_GAUGE_EMPTY);
    char rEmpty[4]          = MS(DEF_R_GAUGE_EMPTY);
    char drPri[2]           = MS(DEF_DR_PRI);
    char drPPo[2]           = MS(DEF_DR_PPO);
    char drRoe[2]           = MS(DEF_DR_ROE);

    char lThreshold[4]      = "0";
    char cThreshold[4]      = "0";
    char rThreshold[4]      = "0";

    char tcdIP[32]          = DEF_TCD_IP;
    //char useTCDS[4]         = MS(DEF_USE_TCDS);
    char useNM[2]           = MS(DEF_USE_NM);
    char useFPO[2]          = MS(DEF_USE_FPO);
    char playALsnd[2]       = MS(DEF_PLAY_ALM_SND);
    char SEA[2]             = MS(DEF_SUP_ALM);
    char SEAdelay[4]        = MS(DEF_SEA_DELAY);

    char TCDpresent[2]      = MS(DEF_TCD_PRES);
    char noETTOLead[2]      = MS(DEF_NO_ETTO_LEAD);

    char CfgOnSD[2]         = MS(DEF_CFG_ON_SD);

    char dsPlayO[2]         = "0";
    char dsPlayTCD[2]       = "0";
    char dsPlayTCDO[2]      = "0";
    char dsPlayTCDS[2]      = "1";

    char dsPlay[2]          = MS(DEF_DS_PLAY);
    char dsCOnC[2]          = MS(DEF_DS_NC);
    char dsDelay[6]         = MS(DEF_DS_DELAY);
    char dsDelayC[6]        = MS(DEF_DS_DELAY);
    char dsTTout[2]         = MS(DEF_DS_TTOUT);

    char gaugeIDA[4]        = MS(DEF_GAUGE_TYPE);
    char gaugeIDB[4]        = MS(DEF_GAUGE_TYPE);
    char gaugeIDC[4]        = MS(DEF_GAUGE_TYPE);

#ifdef HAVE_MQTT  
    char useMQTT[2]         = "0";
    char mqttVers[2]        = "0"; // 0 = 3.1.1, 1 = 5.0
    char mqttServer[80];           // ip or domain [:port]  
    char mqttUser[128];            // user[:pass] (UTF8)
    char pubMP[2]           = "0"; // 1:Publish music player status to bttf/dg/mpstatus, 0: Don't
#endif 

    // Kludge for CP
    char Vol[4];
    char musicFolder[2];
    char shuffle[2];
    char upd[2];
    char ecmKludge[2]       = "0";  // MUST BE 0
};

struct IPSettings {
    char ip[20]       = "";
    char gateway[20]  = "";
    char netmask[20]  = "";
    char dns[20]      = "";
};

extern struct Settings settings;
extern struct IPSettings ipsettings;

extern bool   haveFS;
extern bool   haveSD;
extern bool   FlashROMode;
extern const char rspv[];

extern bool   haveSoundPack;

extern uint8_t musFolderNum;

#endif
