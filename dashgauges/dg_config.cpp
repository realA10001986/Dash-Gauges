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

#include "dg_global.h"

#define ARDUINOJSON_USE_LONG_LONG 0
#define ARDUINOJSON_USE_DOUBLE 0
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 0
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_DECODE_UNICODE 0
#define ARDUINOJSON_ENABLE_STD_STREAM 0
#define ARDUINOJSON_ENABLE_STD_STRING 0
#define ARDUINOJSON_ENABLE_NAN 0
#include <ArduinoJson.h>  // https://github.com/bblanchon/ArduinoJson
#include "src/SD/SD-new.h"
#include <SPI.h>
#include <FS.h>
#define MYNVS LittleFS
#include <LittleFS.h>
#include <Update.h>

#include "dg_config.h"
#include "dg_audio.h"
#include "dg_main.h"
#include "dgdisplay.h"
#include "dg_wifi.h"

// SPI speed for SD. We used 16000000 in the past,
// but since we have short traces and likely no
// extender, we go a bit higher now.
// 25000000 is max for SD, 20000000 is max for MMC
// SD-code automatically limits according to card type
#define SD_SPI_FREQ 20000000

// Settings transition, stage 2: Assume new settings
// are present, but still delete obsolete files.
#define SETTINGS_TRANSITION_2

// Size of main config JSON
// Needs to be adapted when config grows
#define JSON_SIZE 2500
#if ARDUINOJSON_VERSION_MAJOR >= 7
#error "ArduinoJSON v7 not supported"
#define DECLARE_S_JSON(x,n) JsonDocument n;
#define DECLARE_D_JSON(x,n) JsonDocument n;
#else
#define DECLARE_S_JSON(x,n) StaticJsonDocument<x> n;
#define DECLARE_D_JSON(x,n) DynamicJsonDocument n(x);
#endif 

#define SND_REQ_VERSION "DG08"
#define AC_FMTV 4

Settings settings;
IPSettings ipsettings;

// Secondary settings
// Do not change or insert new values, this
// struct is saved as such. Append new stuff.
static struct [[gnu::packed]] {
    uint8_t  curVolume    = DEFAULT_VOLUME;
    uint8_t  showUpdAvail = 1;
    uint8_t  updateV      = 0;
    uint8_t  updateR      = 0;
    uint8_t  carMode      = 0;
    uint8_t  dialogVol    = DEFAULT_DIAGVOL;
} secSettings;

// Tertiary settings (SD only)
// Do not change or insert new values, this
// struct is saved as such. Append new stuff.
static struct [[gnu::packed]] {
    uint8_t  musFolderNum = 0;
    uint8_t  mpShuffle    = 0;
} terSettings;

static int      secSetValidBytes = 0;
static uint32_t secSettingsHash  = 0;
static int      terSetValidBytes = 0;
static uint32_t terSettingsHash  = 0;

static uint32_t mainConfigHash = 0;
static uint32_t ipHash = 0;

static const char *CONFN  = "/DGA.bin";
static const char *CONFND = "/DGA.old";
static const char *CONID  = "DGAA";
const char        rspv[] = SND_REQ_VERSION;
static bool       newSPAvail = false;
bool              haveSoundPack = false;
static char       *uploadFileNames[MAX_SIM_UPLOADS] = { NULL };
static char       *uploadRealFileNames[MAX_SIM_UPLOADS] = { NULL };

static const uint32_t cc_table[] = {
    0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
    0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
    0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
    0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c
};

static const char *cfgName    = "/dgconfig.json";   // Main config (flash)
static const char *ipCfgName  = "/dgipcfg";         // IP config (flash)
static const char *secCfgName = "/dg2cfg";          // Secondary settings (flash/SD)
static const char *terCfgName = "/dg3cfg";          // Tertiary settings (SD)

#ifdef SETTINGS_TRANSITION_2
static const char * const obsFiles[] = {
    "/dgipcfg.json", "/dgvolcfg.json", "/dgmcfg.json", "/_installing.mp3",
    NULL
};
#endif

static const char *fsNoAvail = "File System not available";
#ifdef DG_DBG
static const char *failFileWrite = "Failed to open file for writing";
static const char *badConfig = "Settings bad/missing/incomplete; writing new file";
#endif

bool haveFS = false;
bool haveSD = false;
static bool configOnSD = false;

bool FlashROMode = false;

uint8_t musFolderNum = 0;

static uint8_t*  (*r)(uint8_t *, uint32_t, int);

/*
 * Format Flash FS
 */

static bool formatFlashFS(bool userSignal)
{
    bool ret = false;

    if(userSignal) {
        // Show the user some action
        showWaitSequence();
    } else {
        #ifdef DG_DBG
        Serial.println("Formatting flash FS");
        #endif
    }

    MYNVS.format();
    if(MYNVS.begin()) ret = true;

    if(userSignal) {
        endWaitSequence();
    }

    return ret;
}

/*
 * Unmount filesystems
 */

void unmount_fs()
{
    if(haveFS) {
        MYNVS.end();
        #ifdef DG_DBG
        Serial.println("Unmounted Flash FS");
        #endif
        haveFS = false;
    }
    if(haveSD) {
        SD.end();
        #ifdef DG_DBG
        Serial.println("Unmounted SD card");
        #endif
        haveSD = false;
    }
}

/*
 * Generic file readers/writers
 */

unsigned int check_file_len(const char *fn, int& srcMedium, uint8_t *tbuf, uint32_t tsz)
{
    unsigned int s = 0;
    File file;

    if(FlashROMode || srcMedium > 0) {
        if(haveSD) {
            file = SD.open(fn, FILE_READ);
            srcMedium = 1;
        }
    } else if(haveFS) {
        file = MYNVS.open(fn, FILE_READ);
        srcMedium = 0;
    } else
        return 0;
        
    if(file) {
        s = file.size();
        if(tbuf && tsz) {
            if(file.read(tbuf, tsz) != tsz) s = 0;
        }
        file.close();
    }

    return s;
}

static void deleteFileFromFS(const char *fn)
{
    if(haveFS) {
        MYNVS.remove(fn);
    }
}

void deleteFileFromSD(const char *fn)
{
    if(haveSD) {
        SD.remove(fn);
    }
}

static bool readFile(File& myFile, uint8_t *buf, int len)
{
    if(myFile) {
        size_t bytesr = myFile.read(buf, len);
        myFile.close();
        return (bytesr == len);
    } else
        return false;
}

static bool readFileU(File& myFile, uint8_t*& buf, int& len)
{
    if(myFile) {
        if((len = myFile.size())) {
            buf = (uint8_t *)malloc(len+1);
            if(buf) {
                buf[len] = 0;
                return readFile(myFile, buf, len);
            }
        }
        myFile.close();
    }
    return false;
}

// Read file of unknown size from SD
static bool readFileFromSDU(const char *fn, uint8_t*& buf, int& len)
{   
    if(!haveSD)
        return false;

    File myFile = SD.open(fn, FILE_READ);
    return readFileU(myFile, buf, len);
}

// Read file of unknown size from NVS
static bool readFileFromFSU(const char *fn, uint8_t*& buf, int& len)
{   
    if(!haveFS || !MYNVS.exists(fn))
        return false;

    File myFile = MYNVS.open(fn, FILE_READ);
    return readFileU(myFile, buf, len);
}

// Read file of known size from SD
bool readFileFromSD(const char *fn, uint8_t *buf, int len)
{   
    if(!haveSD)
        return false;

    File myFile = SD.open(fn, FILE_READ);
    return readFile(myFile, buf, len);
}

// Read file of known size from NVS
/*
static bool readFileFromFS(const char *fn, uint8_t *buf, int len)
{
    if(!haveFS || !MYNVS.exists(fn))
        return false;

    File myFile = MYNVS.open(fn, FILE_READ);
    return readFile(myFile, buf, len);
}
*/

static bool writeFile(File& myFile, uint8_t *buf, int len)
{
    if(myFile) {
        size_t bytesw = myFile.write(buf, len);
        myFile.close();
        return (bytesw == len);
    } else
        return false;
}

// Write file to SD
bool writeFileToSD(const char *fn, uint8_t *buf, int len)
{
    if(!haveSD)
        return false;

    File myFile = SD.open(fn, FILE_WRITE);
    return writeFile(myFile, buf, len);
}

// Write file to NVS
static bool writeFileToFS(const char *fn, uint8_t *buf, int len)
{
    if(!haveFS)
        return false;

    File myFile = MYNVS.open(fn, FILE_WRITE);
    return writeFile(myFile, buf, len);
}

/*
 * Config file handling
 */

static uint8_t cfChkSum(const uint8_t *buf, int len)
{
    uint16_t s = 0;
    while(len--) {
        s += *buf++;
    }
    s = (s >> 8) + (s & 0xff);
    s += (s >> 8);
    return (uint8_t)(~s);
}

static bool loadConfigFile(const char *fn, uint8_t *buf, int len, int& validBytes, int forcefs = 0)
{
    bool haveConfigFile = false;
    int fl;
    uint8_t *bbuf = NULL;

    // forcefs: > 0: SD only; = 0 either (configOnSD); < 0: Flash if !FlashROMode, SD if FlashROMode

    if(haveSD && ((!forcefs && configOnSD) || forcefs > 0 || (forcefs < 0 && FlashROMode))) {
        haveConfigFile = readFileFromSDU(fn, bbuf, fl);
    }
    if(!haveConfigFile && haveFS && (!forcefs || (forcefs < 0 && !FlashROMode))) {
        haveConfigFile = readFileFromFSU(fn, bbuf, fl);
    }
    if(haveConfigFile && (fl < 2)) haveConfigFile = false;
    if(haveConfigFile) {
        uint8_t chksum = cfChkSum(bbuf, fl - 1);
        if((haveConfigFile = (bbuf[fl - 1] == chksum))) {
            validBytes = bbuf[0] | (bbuf[1] << 8);
            memcpy(buf, bbuf + 2, min(len, validBytes));
            haveConfigFile = true; //(len <= validBytes);
            #ifdef DG_DBG
            Serial.printf("loadConfigFile: loaded %s: need %d, got %d bytes: ", fn, len, validBytes);
            for(int k = 0; k < len; k++) Serial.printf("%02x ", buf[k]);
            Serial.printf("chksum %02x\n", chksum);
            #endif
        } else {
            #ifdef DG_DBG
            Serial.printf("loadConfigFile: Bad checksum %02x %02x\n", chksum, bbuf[fl - 1]);
            #endif
        }
    }

    if(bbuf) free(bbuf);

    return haveConfigFile;
}

static bool saveConfigFile(const char *fn, uint8_t *buf, int len, int forcefs = 0)
{
    uint8_t *bbuf;
    bool ret = false;

    if(!(bbuf = (uint8_t *)malloc(len + 3)))
        return false;

    bbuf[0] = len & 0xff;
    bbuf[1] = len >> 8;
    memcpy(bbuf + 2, buf, len);
    bbuf[len + 2] = cfChkSum(bbuf, len + 2);
    
    #ifdef DG_DBG
    Serial.printf("saveConfigFile: %s: ", fn);
    for(int k = 0; k < len + 3; k++) Serial.printf("0x%02x ", bbuf[k]);
    Serial.println("");
    #endif

    if((!forcefs && configOnSD) || forcefs > 0 || (forcefs < 0 && FlashROMode)) {
        ret = writeFileToSD(fn, bbuf, len + 3);
    } else if(haveFS) {
        ret = writeFileToFS(fn, bbuf, len + 3);
    }

    free(bbuf);

    return ret;
}

static uint32_t calcHash(uint8_t *buf, int len, uint32_t sh = 0)
{
    uint32_t hash = sh ? sh : 2166136261UL;
    for(int i = 0; i < len; i++) {
        hash = (hash ^ buf[i]) * 16777619;
    }
    return hash;
}

static uint8_t *f(uint8_t *buf, uint32_t sh, int l)
{
    uint32_t *u = (uint32_t*)buf, ch = calcHash(buf, l, sh);
    l >>= 2;
    while(l--) { u[l] ^= ch; ch <<= 3; ch += l&7; }
    return buf;
}

static uint32_t h(uint8_t *buf, uint32_t l, uint32_t m)
{
    uint8_t  cc = cc_table[m] & 0x7f;
    uint32_t ll = l;

    while(l--) { *buf = (*buf^cc) - cc; buf++; }

    return ll;
}

static bool saveSecSettings(bool useCache)
{
    uint32_t oldHash = secSettingsHash;

    secSettingsHash = calcHash((uint8_t *)&secSettings, sizeof(secSettings));
    
    if(useCache) {
        if(oldHash == secSettingsHash) {
            #ifdef DG_DBG
            Serial.printf("saveSecSettings: Data up to date, not writing (%x)\n", secSettingsHash);
            #endif
            return true;
        }
    }
    
    return saveConfigFile(secCfgName, (uint8_t *)&secSettings, sizeof(secSettings), 0);
}

static bool saveTerSettings(bool useCache)
{
    if(!haveSD)
        return false;

    uint32_t oldHash = terSettingsHash;
    
    terSettingsHash = calcHash((uint8_t *)&terSettings, sizeof(terSettings));
    
    if(useCache) {
        if(oldHash == terSettingsHash) {
            #ifdef DG_DBG
            Serial.printf("saveTerSettings: Data up to date, not writing (%x)\n", terSettingsHash);
            #endif
            return true;
        }
    }
    
    return saveConfigFile(terCfgName, (uint8_t *)&terSettings, sizeof(terSettings), 1);
}

/*
 *  Load/save volume
 */

void loadCurVolume()
{
    if(secSettings.curVolume <= VOL_LEVELS - 1) {
        aud_state.curVolume = secSettings.curVolume;
    }
    if(secSettings.dialogVol <= VOL_LEVELS - 1) {
        dialogVol  = secSettings.dialogVol;
    }
}

void storeCurVolume()
{
    // Used to keep secSettings up-to-date in case
    // of delayed save
    secSettings.curVolume = aud_state.curVolume;
    secSettings.dialogVol = dialogVol;
}

void saveCurVolume()
{
    storeCurVolume();
    saveSecSettings(true);
}

/*
 *  Load/save "show update notification at boot"
 */

static void loadUpdAvail()
{
    showUpdAvail = !!secSettings.showUpdAvail;
}

void saveUpdAvail()
{
    secSettings.showUpdAvail = showUpdAvail ? 1 : 0;
    saveSecSettings(true);
}

/*
 *  Load/save curr version
 */

void loadUpdVers(int &v, int& r)
{
    v = secSettings.updateV;
    r = secSettings.updateR;
}

void saveUpdVers(int v, int r)
{
    secSettings.updateV = v;
    secSettings.updateR = r;
    saveSecSettings(true);
}

// Special for CP where several settings are possibly
// changed at the same time. We don't want to write the
// file more than once.
void saveAllSecCP()
{
    secSettings.showUpdAvail = showUpdAvail ? 1 : 0;
    storeCurVolume();
    saveSecSettings(true);
}

/*
 *  Load/save carMode
 */

static void loadCarMode()
{
    carMode = !!secSettings.carMode;
}

void saveCarMode()
{
    secSettings.carMode = carMode ? 1 : 0;
    saveSecSettings(true);
}

/*
 * Load/save Music Folder Number
 */

void loadMusFoldNum()
{
    if(terSettings.musFolderNum <= 9) {
        musFolderNum = terSettings.musFolderNum;
    }
}

void saveMusFoldNum()
{
    terSettings.musFolderNum = musFolderNum;
    saveTerSettings(true);
}

void loadShuffle()
{
    aud_state.mpShuffle = terSettings.mpShuffle;
}

void saveShuffle()
{
    terSettings.mpShuffle = aud_state.mpShuffle;
    saveTerSettings(true);
    updateConfigPortalShufValues();
}

// Special for CP where several settings are possibly
// changed at the same time. We don't want to write the
// file more than once.
void saveAllTerCP()
{
    terSettings.musFolderNum = musFolderNum;
    terSettings.mpShuffle = aud_state.mpShuffle;
    saveTerSettings(true);
}

/*
 * Helpers for JSON config files
 */
static DeserializationError readJSONCfgFile(JsonDocument& json, File& configFile, uint32_t *readHash = NULL)
{
    const char *buf = NULL;
    size_t bufSize = configFile.size();
    DeserializationError ret;

    if(!bufSize) 
        return DeserializationError::InvalidInput;

    if(!(buf = (const char *)malloc(bufSize + 1))) {
        #ifdef DG_DBG
        Serial.printf("rJSON: Buffer allocation failed (%d)\n", bufSize);
        #endif
        return DeserializationError::NoMemory;
    }

    memset((void *)buf, 0, bufSize + 1);

    configFile.read((uint8_t *)buf, bufSize);

    #ifdef DG_DBG
    Serial.println(buf);
    #endif

    if(readHash) {
        *readHash = calcHash((uint8_t *)buf, bufSize);
    }
    
    ret = deserializeJson(json, buf);

    free((void *)buf);

    return ret;
}

static bool writeJSONCfgFile(const JsonDocument& json, const char *fn, bool useSD, uint32_t oldHash = 0, uint32_t *newHash = NULL)
{
    char *buf;
    size_t bufSize = measureJson(json);
    bool success = false;

    if(!(buf = (char *)malloc(bufSize + 1))) {
        #ifdef DG_DBG
        Serial.printf("wJSON: Buffer allocation failed (%d)\n", bufSize);
        #endif
        return false;
    }

    memset(buf, 0, bufSize + 1);
    serializeJson(json, buf, bufSize);

    #ifdef DG_DBG
    Serial.printf("Writing %s to %s\n", fn, useSD ? "SD" : "FS");
    Serial.println((const char *)buf);
    #endif

    if(oldHash || newHash) {
        uint32_t newH = calcHash((uint8_t *)buf, bufSize);
        
        if(newHash) *newHash = newH;
    
        if(oldHash) {
            if(oldHash == newH) {
                #ifdef DG_DBG
                Serial.printf("Not writing %s, hash identical (%x)\n", fn, oldHash);
                #endif
                free(buf);
                return true;
            }
        }
    }

    if(useSD) {
        success = writeFileToSD(fn, (uint8_t *)buf, (int)bufSize);
    } else {
        success = writeFileToFS(fn, (uint8_t *)buf, (int)bufSize);
    }

    free(buf);

    #ifdef DG_DBG
    if(!success) {
        Serial.printf("wJSON: %s\n", failFileWrite);
    }
    #endif

    return success;
}

static bool CopyTextParm(const char *json, char *setting, int setSize)
{
    if(!json) return true;
    
    memset(setting, 0, setSize);
    strncpy(setting, json, setSize - 1);
    return false;
}

static bool CopyCBParm(const char *json, char *text, int setDefault)
{
    text[1] = 0;
    
    if(json && (*json == '0' || *json == '1')) {
        *text = *json;
        return false;
    }

    *text = setDefault ? '1' : '0';

    return true;
}

static bool CopyCheckValidNumParm(const char *json, char *text, int lowerLim, int upperLim, int setDefault)
{
    bool ret = true;
    int t = setDefault;

    if(json) {
        int u = atoi(json);    
        if(u >= lowerLim && u <= upperLim) {
            t = u;
            ret = false;
        }
    }

    // Re-do to get rid of formatting errors (eg "000")
    sprintf(text, "%d", t);

    return ret;
}

bool evalBool(char *s)
{
    if(*s == '0') return false;
    return true;
}

/*
 * Main settings
 */

void clearWiFiCredentials()
{
    memset(settings.ssid, 0, sizeof(settings.ssid));
    memset(settings.pass, 0, sizeof(settings.pass));
    memset(settings.bssid, 0, sizeof(settings.bssid));
}

static void initSettings()
{
    // Initialize uninitialized Settings members

    clearWiFiCredentials();

    *settings.cm_pass = 0;
    *settings.cm_bssid = 0;

    *settings.systemID = 0;
    *settings.appw = 0;

    #ifdef HAVE_MQTT
    *settings.mqttServer = 0;
    *settings.mqttUser = 0;
    #endif
}

static bool read_settings(File configFile, int cfgReadCount)
{
    const char *funcName = "read_settings";
    bool wd = false;
    size_t jsonSize = 0;
    DECLARE_D_JSON(JSON_SIZE,json);

    if(!readJSONCfgFile(json, configFile, &mainConfigHash)) {
      
        #if ARDUINOJSON_VERSION_MAJOR < 7
        jsonSize = json.memoryUsage();
        if(jsonSize > JSON_SIZE) {
            Serial.printf("%s: ERROR: Config file too large (%d vs %d), memory corrupted, awaiting doom.\n", funcName, jsonSize, JSON_SIZE);
        }
        
        #ifdef DG_DBG
        if(jsonSize > JSON_SIZE - 256) {
              Serial.printf("%s: WARNING: JSON_SIZE needs to be adapted **************\n", funcName);
        }
        Serial.printf("%s: Size of document: %d (JSON_SIZE %d)\n", funcName, jsonSize, JSON_SIZE);
        serializeJson(json, Serial);
        Serial.println(" ");
        #endif
        #endif

        // WiFi Configuration

        if(!cfgReadCount) {
            clearWiFiCredentials();
        }

        if(json["ssid"]) {
            clearWiFiCredentials();
            strncpy(settings.ssid, json["ssid"], sizeof(settings.ssid) - 1);
            if(json["pass"]) {
                strncpy(settings.pass, json["pass"], sizeof(settings.pass) - 1);
            }
            if(json["bssid"]) {
                strncpy(settings.bssid, json["bssid"], sizeof(settings.bssid) - 1);
            }
        } else {
            if(!cfgReadCount) {
                // Set a marker for "no ssid tag in config file", ie read from NVS.
                settings.ssid[1] = 'X';
            } else if(settings.ssid[0] || settings.ssid[1] != 'X') {
                // FlashRO: If flash-config didn't set the marker, write new file 
                // with ssid/pass from flash-config
                wd = true;
            }
        }

        wd |= CopyTextParm(json["cmsid"], settings.cm_ssid, sizeof(settings.cm_ssid));
        wd |= CopyTextParm(json["cmpwd"], settings.cm_pass, sizeof(settings.cm_pass));
        wd |= CopyTextParm(json["cmbid"], settings.cm_bssid, sizeof(settings.cm_bssid));

        wd |= CopyTextParm(json["hostName"], settings.hostName, sizeof(settings.hostName));
        wd |= CopyCheckValidNumParm(json["wifiConRetries"], settings.wifiConRetries, 1, 10, DEF_WIFI_RETRY);

        wd |= CopyTextParm(json["systemID"], settings.systemID, sizeof(settings.systemID));
        wd |= CopyTextParm(json["appw"], settings.appw, sizeof(settings.appw));
        wd |= CopyCheckValidNumParm(json["apch"], settings.apChnl, 0, 11, DEF_AP_CHANNEL);
        wd |= CopyCheckValidNumParm(json["wAOD"], settings.wifiAPOffDelay, 0, 99, DEF_WIFI_APOFFDELAY);

        // Settings

        wd |= CopyCheckValidNumParm(json["aRef"], settings.autoRefill, 0, 360, DEF_AUTO_REFILL);
        wd |= CopyCheckValidNumParm(json["aMut"], settings.autoMute, 0, 360, DEF_AUTO_MUTE);

        wd |= CopyCheckValidNumParm(json["ssTimer"], settings.ssTimer, 0, 999, DEF_SS_TIMER);

        wd |= CopyCheckValidNumParm(json["lIdle"], settings.lIdle, 0, 100, DEF_L_GAUGE_IDLE);
        wd |= CopyCheckValidNumParm(json["cIdle"], settings.cIdle, 0, 100, DEF_C_GAUGE_IDLE);
        wd |= CopyCheckValidNumParm(json["rIdle"], settings.rIdle, 0, 100, DEF_R_GAUGE_IDLE);
        wd |= CopyCheckValidNumParm(json["lEmpty"], settings.lEmpty, 0, 100, DEF_L_GAUGE_EMPTY);
        wd |= CopyCheckValidNumParm(json["cEmpty"], settings.cEmpty, 0, 100, DEF_C_GAUGE_EMPTY);
        wd |= CopyCheckValidNumParm(json["rEmpty"], settings.rEmpty, 0, 100, DEF_R_GAUGE_EMPTY);

        wd |= CopyCBParm(json["drPri"], settings.drPri, DEF_DR_PRI);
        wd |= CopyCBParm(json["drPPo"], settings.drPPo, DEF_DR_PPO);
        wd |= CopyCBParm(json["drRoe"], settings.drRoe, DEF_DR_ROE);

        wd |= CopyCheckValidNumParm(json["lTh"], settings.lThreshold, 0, 99, 0);
        wd |= CopyCheckValidNumParm(json["cTh"], settings.cThreshold, 0, 99, 0);
        wd |= CopyCheckValidNumParm(json["rTh"], settings.rThreshold, 0, 99, 0);

        wd |= CopyTextParm(json["tcdIP"], settings.tcdIP, sizeof(settings.tcdIP));
        //wd |= CopyCBParm(json["useTCDS"], settings.useTCDS, DEF_USE_TCDS);
        wd |= CopyCBParm(json["useNM"], settings.useNM, DEF_USE_NM);
        wd |= CopyCBParm(json["useFPO"], settings.useFPO, DEF_USE_FPO);
        wd |= CopyCBParm(json["playALsnd"], settings.playALsnd, DEF_PLAY_ALM_SND);
        wd |= CopyCBParm(json["sea"], settings.SEA, DEF_SUP_ALM);
        wd |= CopyCheckValidNumParm(json["sead"], settings.SEAdelay, 0, 360, DEF_SEA_DELAY);

        wd |= CopyCBParm(json["TCDpresent"], settings.TCDpresent, DEF_TCD_PRES);
        wd |= CopyCBParm(json["noETTOLead"], settings.noETTOLead, DEF_NO_ETTO_LEAD);

        wd |= CopyCBParm(json["CfgOnSD"], settings.CfgOnSD, DEF_CFG_ON_SD);
        
        #ifdef HAVE_DOORSWITCH
        wd |= CopyCBParm(json["dsPlyO"], settings.dsPlayO, 0);
        wd |= CopyCBParm(json["dsTCD"], settings.dsPlayTCD, 0);
        wd |= CopyCBParm(json["dsTCDO"], settings.dsPlayTCDO, 0);
        wd |= CopyCBParm(json["dsTCDS"], settings.dsPlayTCDS, 1);
        #endif

        #ifdef HAVE_DOORSWITCH
        wd |= CopyCBParm(json["dsPlay"], settings.dsPlay, DEF_DS_PLAY);
        wd |= CopyCBParm(json["dsCOnC"], settings.dsCOnC, DEF_DS_NC);
        wd |= CopyCheckValidNumParm(json["dsDelay"], settings.dsDelay, 0, 5000, DEF_DS_DELAY);
        wd |= CopyCheckValidNumParm(json["dsDelC"], settings.dsDelayC, 0, 5000, DEF_DS_DELAY);
        wd |= CopyCBParm(json["dsTTO"], settings.dsTTout, DEF_DS_TTOUT);
        #endif

        wd |= CopyCheckValidNumParm(json["gaugeIDA"], settings.gaugeIDA, 0, gauges.max_id_small, DEF_GAUGE_TYPE);
        wd |= CopyCheckValidNumParm(json["gaugeIDB"], settings.gaugeIDB, 0, gauges.max_id_small, DEF_GAUGE_TYPE);
        wd |= CopyCheckValidNumParm(json["gaugeIDC"], settings.gaugeIDC, 0, gauges.max_id_large, DEF_GAUGE_TYPE);

        #ifdef HAVE_MQTT
        wd |= CopyCBParm(json["useMQTT"], settings.useMQTT, 0);
        wd |= CopyTextParm(json["mqttServer"], settings.mqttServer, sizeof(settings.mqttServer));
        wd |= CopyCheckValidNumParm(json["mqttV"], settings.mqttVers, 0, 1, 0);
        wd |= CopyTextParm(json["mqttUser"], settings.mqttUser, sizeof(settings.mqttUser));
        wd |= CopyCBParm(json["pMP"], settings.pubMP, 0);
        #endif

    } else {

        wd = true;

    }

    return wd;
}

void write_settings()
{
    const char *funcName = "write_settings";
    DECLARE_D_JSON(JSON_SIZE,json);

    if(!haveFS && !FlashROMode) {
        Serial.printf("%s: %s\n", funcName, fsNoAvail);
        return;
    }

    #ifdef DG_DBG
    Serial.printf("%s: Writing config file\n", funcName);
    #endif

    // Write this only if either set, or also present in file read earlier
    if(settings.ssid[0] || settings.ssid[1] != 'X') {
        json["ssid"] = (const char *)settings.ssid;
        json["pass"] = (const char *)settings.pass;
        json["bssid"] = (const char *)settings.bssid;
    }

    json["cmsid"] = (const char *)settings.cm_ssid;
    json["cmpwd"] = (const char *)settings.cm_pass;
    json["cmbid"] = (const char *)settings.cm_bssid;

    json["hostName"] = (const char *)settings.hostName;
    json["wifiConRetries"] = (const char *)settings.wifiConRetries;
    
    json["systemID"] = (const char *)settings.systemID;
    json["appw"] = (const char *)settings.appw;
    json["apch"] = (const char *)settings.apChnl;
    json["wAOD"] = (const char *)settings.wifiAPOffDelay;

    json["aRef"] = (const char *)settings.autoRefill;
    json["aMut"] = (const char *)settings.autoMute;
    json["ssTimer"] = (const char *)settings.ssTimer;

    json["lIdle"] = (const char *)settings.lIdle;
    json["cIdle"] = (const char *)settings.cIdle;
    json["rIdle"] = (const char *)settings.rIdle;
    json["lEmpty"] = (const char *)settings.lEmpty;
    json["cEmpty"] = (const char *)settings.cEmpty;
    json["rEmpty"] = (const char *)settings.rEmpty;
    json["drPri"] =  (const char *)settings.drPri;
    json["drPPo"] =  (const char *)settings.drPPo;
    json["drRoe"] =  (const char *)settings.drRoe;

    json["lTh"] = (const char *)settings.lThreshold;
    json["cTh"] = (const char *)settings.cThreshold;
    json["rTh"] = (const char *)settings.rThreshold;
 
    json["tcdIP"] = (const char *)settings.tcdIP;
    //json["useTCDS"] = (const char *)settings.useTCDS;
    json["useNM"] = (const char *)settings.useNM;
    json["useFPO"] = (const char *)settings.useFPO;
    json["playALsnd"] = (const char *)settings.playALsnd;
    json["sea"] = (const char *)settings.SEA;
    json["sead"] = (const char *)settings.SEAdelay;
    
    json["TCDpresent"] = (const char *)settings.TCDpresent;
    json["noETTOLead"] = (const char *)settings.noETTOLead;

    json["CfgOnSD"] = (const char *)settings.CfgOnSD;

    #ifdef HAVE_DOORSWITCH
    json["dsPlyO"] = (const char *)settings.dsPlayO;
    json["dsTCD"] = (const char *)settings.dsPlayTCD;
    json["dsTCDO"] = (const char *)settings.dsPlayTCDO;
    json["dsTCDS"] = (const char *)settings.dsPlayTCDS;
    #endif

    #ifdef HAVE_DOORSWITCH
    json["dsPlay"] = (const char *)settings.dsPlay;
    json["dsCOnC"] = (const char *)settings.dsCOnC;
    json["dsDelay"] = (const char *)settings.dsDelay;
    json["dsDelC"] = (const char *)settings.dsDelayC;
    json["dsTTO"] = (const char *)settings.dsTTout;
    #endif

    json["gaugeIDA"] = (const char *)settings.gaugeIDA;
    json["gaugeIDB"] = (const char *)settings.gaugeIDB;
    json["gaugeIDC"] = (const char *)settings.gaugeIDC;

    #ifdef HAVE_MQTT
    json["useMQTT"] = (const char *)settings.useMQTT;
    json["mqttServer"] = (const char *)settings.mqttServer;
    json["mqttV"] = (const char *)settings.mqttVers;
    json["mqttUser"] = (const char *)settings.mqttUser;
    json["pMP"] = (const char *)settings.pubMP;
    #endif

    writeJSONCfgFile(json, cfgName, FlashROMode, mainConfigHash, &mainConfigHash);
}

static void removeObsFiles()
{
    char oBuf[] = "/0.mp3";
    
    if(MYNVS.exists(oBuf)) {
        #ifdef DG_DBG
        Serial.println("Removing old audio files");
        #endif
        for(int i = 0; i < 10; i++) {
            oBuf[1] = i + '0';
            deleteFileFromFS(oBuf);
        }
        deleteFileFromFS("/dot.mp3");
    }

    #ifdef SETTINGS_TRANSITION_2
    for(int i = 0; ; i++) {
        if(!obsFiles[i]) break;
        deleteFileFromFS(obsFiles[i]);
    }
    #endif
}

void resettofactorydefault()
{
    const char *fns[] = {
        cfgName, ipCfgName, secCfgName, terCfgName
    };
    Settings newSettings;

    for(int i = 0; i < sizeof(fns) / sizeof(fns[0]); i++) {
        deleteFileFromFS(fns[i]);
        deleteFileFromSD(fns[i]);
    }

    // Preserve gauge hardware settings, set rest to default
    memcpy(newSettings.gaugeIDA, settings.gaugeIDA, sizeof(settings.gaugeIDA));
    memcpy(newSettings.gaugeIDB, settings.gaugeIDB, sizeof(settings.gaugeIDB));
    memcpy(newSettings.gaugeIDC, settings.gaugeIDC, sizeof(settings.gaugeIDC));
    memcpy((void *)&settings, (void *)&newSettings, sizeof(settings));
    
    initSettings();   // Initialize uninitialized Settings members
    
    write_settings();
}

/*
 * Re-format flash FS and write back all settings.
 * Used during audio file installation when flash FS needs
 * to be re-formatted.
 * Is never called in FlashROmode.
 * Needs a reboot afterwards!
 */
static void reInstallFlashFS()
{
    // Format partition
    formatFlashFS(false);

    // Rewrite all settings residing in NVS
    #ifdef DG_DBG
    Serial.println("Re-writing main, ip settings and RemoteID");
    #endif

    mainConfigHash = 0;
    write_settings();

    ipHash = 0;
    writeIpSettings();

    if(!configOnSD) {
        #ifdef DG_DBG
        Serial.println("Re-writing secondary settings");
        #endif
        saveSecSettings(false);
    }
}

/* 
 * Copy secondary settings from/to SD if user
 * changed "save to SD"-option in CP
 */
void moveSettings()
{
    if(!haveSD || !haveFS) 
        return;

    if(configOnSD && FlashROMode) {
        #ifdef DG_DBG
        Serial.println("moveSettings: Writing to flash prohibited (FlashROMode), aborting.");
        #endif
        return;
    }

    // Flush pending saves
    flushDelayedSave();

    configOnSD = !configOnSD;
    
    saveSecSettings(false);

    configOnSD = !configOnSD;

    if(configOnSD) {
        deleteFileFromSD(secCfgName);
    } else {
        deleteFileFromFS(secCfgName);
    }
}

/*
 * Sound pack installer
 *
 */

static bool soundpack_present(int& alienVER)
{
    File file;
    uint8_t buf[4];
    const char *fn = "/VER";

    // alienVER is -1 if no VER found,
    //              0 if our VER-type found,
    //              1 if alien VER-type found
    alienVER = -1;

    if(FlashROMode) {
        if(!(file = SD.open(fn, FILE_READ)))
            return false;
    } else {
        // No SD, no FS - don't even bother....
        if(!haveFS)
            return true;
        if(!MYNVS.exists(fn))
            return false;
        if(!(file = MYNVS.open(fn, FILE_READ)))
            return false;
    }

    file.read(buf, 4);
    file.close();

    if(!FlashROMode) {
        alienVER = memcmp(buf, rspv, 2) ? 1 : 0;
    }

    return (!memcmp(buf, rspv, 4));
}

static uint32_t getuint32(uint8_t *buf)
{
    uint32_t t = 0;
    for(int i = 3; i >= 0; i--) {
      t <<= 8;
      t += buf[i];
    }
    return t;
}

static uint32_t ccg(uint32_t cc, uint8_t *buf, int bufSize)
{
    uint8_t  a;
    
    for(int i = 0; i < bufSize; i++) {
        a = buf[i];
        cc = cc_table[(cc ^ a) & 0x0f] ^ (cc >> 4);
        cc = cc_table[(cc ^ (a >> 4)) & 0x0f] ^ (cc >> 4);
    }

    return cc;
}

static uint32_t ccm(uint8_t *buf, int bufSize)
{
    uint32_t cc = ~0L;

    return ~ccg(cc, buf, bufSize);
}

static uint32_t cc(File& f, uint32_t s, uint8_t *buf, uint32_t bufSize)
{
    uint32_t cc = ~0L;
    size_t   rd;

    while((rd = f.read(buf, bufSize))) {
        s -= rd;
        cc = ccg(cc, buf, rd);
    }

    cc ^= s;
        
    return ~cc;
};


static bool dfile_open(File& file, bool tSD, const char *fn, uint32_t s, uint32_t c, bool& sk, uint8_t *buf, int bufSize)
{
    File t;
    fs::FS *myFS = tSD ? (fs::FS*)&SD : (fs::FS*)&MYNVS;

    if(!s) {
        myFS->remove(fn);
        sk = true;
        return true;
    }
    
    if((t = myFS->open(fn, FILE_READ))) {
        if(t.size() == s) {
            if(c == cc(t, s, buf, bufSize)) {
                sk = true;
                return true;
            }
        }
        t.close();
    }

    sk = false;
    return (file = myFS->open(fn, FILE_WRITE));
}

static void dfile_delete(const char *buf1, bool tSD)
{
    if(tSD) 
        deleteFileFromSD(buf1);
    else 
        deleteFileFromFS(buf1);
}

static void cfc(uint8_t *bbuf, int bbufSize, File& sfile, bool doCopy, uint32_t d, int *Err, uint32_t ts)
{
    #ifdef DG_DBG
    static const char *funcName = "cfc";
    #endif
    uint8_t buf1[1+32+4+4];
    uint32_t s, c;
    bool skip = !doCopy, tSD = FlashROMode;
    File dfile;

    buf1[0] = '/';
    sfile.read(buf1 + 1, 32+4+4);
    d += sfile.position();
    s = getuint32(r(buf1 + 1, ts, 32) + 32);
    if(buf1[1] == '_') {
        tSD = true;
        skip = doCopy;
    } else if(buf1[1] == '-') {
        tSD = true;
        strcpy((char *)&buf1[1], (char *)&buf1[2]);
    }
    if(!skip) {
        c = getuint32(buf1 + 1 + 32 + 4);
        if(!dfile_open(dfile, tSD, (const char *)buf1, s, c, skip, bbuf, bbufSize)) {
            Err[0]++;
            Err[1]++;
            Serial.printf("Error opening destination file: %s\n", buf1);
        }
    }
    if(!skip && !Err[0]) {
        uint32_t t = bbufSize;
        #ifdef DG_DBG
        Serial.printf("%s: Opened destination file: %s\n", funcName, (const char *)buf1);
        #endif
        while(s > 0) {
            t = (s < t) ? s : t;
            if(sfile.read(bbuf, t) != t) {
                Err[0]++;
                break;
            }
            if(dfile.write(r(bbuf, d, t), t) != t) {
                Err[0]++;
                Err[1]++;
                break;
            }
            s -= t;
        }
        dfile.close();
        if(Err[0]) dfile_delete((const char *)buf1, tSD);
    } else {
        #ifdef DG_DBG
        Serial.printf("%s: Skipped file: %s\n", funcName, (const char *)buf1);
        #endif
        sfile.seek(sfile.position() + s);
    }
}

bool check_NSPA()
{
    return newSPAvail;
}

bool check_for_new_sp()
{
    bool ret = false;
    uint8_t dbuf[20]; 
    File file;

    if(haveSD && (file = SD.open(CONFN, FILE_READ))) {
        size_t ts = file.read(dbuf, 19);
        ret = ((ts == 19)                              &&
               (idSpCallback(dbuf, ts) == file.size()) &&
               (getuint32(dbuf+15) == ccm(dbuf, 15))   &&
               (!memcmp(dbuf+9, rspv, 4)));
        file.close();
    }

    return ret;
}

size_t idSpCallback(uint8_t *dbuf, size_t len)
{
    size_t t = 0;
    if(len >= 12) {
        if(!memcmp(dbuf, CONID, 4)) {
            t = 1;         
            if((*(dbuf+4) & 0x7f) == AC_FMTV) {
                t = (size_t)getuint32(dbuf+5);
            }
        }
    }
    return t;
}

static void _inst_sp_common(bool isCopy, int *haveErr)
{
    File sfile;
    int i, ii;
    uint32_t ts, c;
    uint8_t *buf;
    #define CBUFSIZE 4096

    haveErr[0] = 1;
    
    if((sfile = SD.open(CONFN, FILE_READ))) {
        if((buf = (uint8_t *)malloc(CBUFSIZE))) {
            ts = sfile.size();
            if(sfile.read(buf, 19) == 19) {
                haveErr[0] = 0;
                for(i = 0, ii = *(buf + 14), c = ccm(buf, 19); i < ii; i++) {
                    cfc(buf, CBUFSIZE, sfile, isCopy, c, haveErr, ts);
                    if(haveErr[0]) break;
                }
            }
            free(buf);
        }
        sfile.close();
    }
    #undef CBUFSIZE
}

bool prepare_install_sp()
{
    int haveErr[2] = { 0 };
    
    if(!newSPAvail)
        return true;

    _inst_sp_common(false, haveErr);

    return (haveErr[0] == 0);
}

// Returns false if copy failed because of a write error (which 
//    might be cured by a reformat of the FlashFS)
// Returns true if ok or source error (file missing, read error)
// Sets delIDfile to true in any case (to avoid repeated flash-hurting attempts)
static bool install_sp(bool& delIDfile)
{
    int haveErr[2] = { 0 };

    if(!newSPAvail) {
        delIDfile = false;
        return true;
    }

    _inst_sp_common(true, haveErr);
    
    delIDfile = true;   // (haveErr[0] == 0);

    return (haveErr[1] == 0);
}

static void delete_ID_file()
{
    if(haveSD && newSPAvail) {
        deleteFileFromSD(CONFND);
        SD.rename(CONFN, CONFND);
    }
}

void do_install_sp()
{
    bool delIDfile = false;

    if((!install_sp(delIDfile)) && !FlashROMode) {
        // If copy fails because of a write error, re-format flash FS
        reInstallFlashFS();
        install_sp(delIDfile);// Retry copy
    }

    if(haveSD) {
        deleteFileFromSD("/_installing.mp3");
    }

    if(delIDfile) {
        delete_ID_file();
    } else {
        showCopyError();
        mydelay(5000);
    }
    
    mydelay(500);
    allOff();

    flushDelayedSave();

    unmount_fs();
    delay(1000);
    
    esp_restart();
}

/* 
 * Firmware update from SD card 
 *
 */

static void fw_error_blink(int n)
{
    bool leds = false;

    for(int i = 0; i < n * 2; i++) {
        leds = !leds;
        digitalWrite(EMPTY_LED_PIN, leds ? HIGH : LOW);
        delay(500);
    }
    digitalWrite(EMPTY_LED_PIN, LOW);
}

static void fw_spinner(unsigned long& lm, bool& leds)
{
    if(millis() - lm > 1000) {
        leds = !leds;
        digitalWrite(EMPTY_LED_PIN, leds ? HIGH : LOW);
        lm = millis();
    }
}

//#define SEARCH_FW
static void firmware_update()
{
    static const char *upderr  = "Update error %d\n";
    static const char *fwfnold = "/dgfw.old";
    unsigned long lastMillis = millis();
    File     myFile;
    size_t   bufSize, s; nt;
    bool     leds = false;
    uint8_t  *buf;
#ifdef SEARCH_FW
    static const char *fwfnstr = "gauges";
    const char *fn = NULL;
    unsigned int l;
    File     origin;
    String   fileName;
    bool     isDir;
#else
    const char *fn = "/dgfw.bin";
#endif
    
#ifdef SEARCH_FW
    if((origin = SD.open("/"))) {
        while(1) {
            fileName = origin.getNextFileName(&isDir);
            if(!(l = fileName.length())) break;
            else if(isDir || (l < 1 + sizeof(fwfnstr) + 4)) continue;
            fileName.toLowerCase();
            fn = fileName.c_str();
            if((fn[1] != '.') && !strcmp(fn + l - 4, ".bin")) {
                if(strstr(fn, fwfnstr)) {
                    if((myFile = SD.open(fn, FILE_READ))) {
                        Serial.printf("Installing '%s'\n", fn);
                        break;
                    }
                }
            }
            fn = NULL;
        }
        origin.close();
    }
    if(!fn) return;
#else
    if(!(myFile = SD.open(fn, FILE_READ)))
        return;
#endif

    bufSize = 4096;
    if(!(buf = (uint8_t *)malloc(bufSize))) {
        bufSize = 1024;
        if(!(buf = (uint8_t *)malloc(bufSize))) {
            goto fw_cleanup;
        }
    }

    pinMode(EMPTY_LED_PIN, OUTPUT);
    digitalWrite(EMPTY_LED_PIN, LOW);

    if(myFile.read(buf, 12) == 12) {
        if(idCFCallback(buf, 12)) {
            size_t t, dfs = (size_t)(((uint32_t *)buf)[2]);
            File myOFile = SD.open(CONFN, FILE_WRITE);
            t = dfs;
            if(myOFile) {
                while((s = t > bufSize ? bufSize : t)) {
                    if(myFile.read(buf, s) != s) {
                        fw_error_blink(3);
                        break;
                    } else if(myOFile.write(buf, s) != s) {
                        fw_error_blink(4);
                        break;
                    }
                    t -= s;
                    fw_spinner(lastMillis, leds);
                }
                myOFile.close();
            }
            if(t) {
                deleteFileFromSD(CONFN);
                myFile.seek(12 + dfs);
            }
        } else {
            myFile.seek(0);
        }
    } else {
        fw_error_blink(2);
        goto fw_cleanup;
    }
    
    if(!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        Serial.printf(upderr, Update.getError());
        fw_error_blink(5);
        goto fw_cleanup;
    }

    while((s = myFile.read(buf, bufSize))) {
        if(Update.write(buf, s) != s) {
            break;
        }
        fw_spinner(lastMillis, leds);
    }
 
    if(Update.hasError() || !Update.end(true)) {
        Serial.printf(upderr, Update.getError());
        fw_error_blink(5);
    } 
    myFile.close();
    // Rename/remove in any case, we don't
    // want an update loop hammer our flash
    deleteFileFromSD(fwfnold);
    SD.rename(fn, fwfnold);
    unmount_fs();
    fw_error_blink(0);
    delay(1000);
    esp_restart();

 fw_cleanup:
    free(buf);
    myFile.close();
}

/*
 * read_boot_config()
 *
 */

static bool checkforReset(int pin, int num)
{        
    delay(50);
    if(digitalRead(pin)) {

        unsigned long mnow = millis();
        bool ssState, newSSState;
        int ssCount = 0;
        int ledpin = EMPTY_LED_PIN;
        
        ssState = digitalRead(SIDESWITCH_PIN);

        // Pre-maturely use empty led
        pinMode(ledpin, OUTPUT);
        digitalWrite(ledpin, HIGH);
        delay(200);
        digitalWrite(ledpin, LOW);

        while(1) {
            if(millis() - mnow > 10*1000) break;
            if(!digitalRead(pin)) {
                delay(50);
                if(!digitalRead(pin)) break;
            }

            digitalWrite(ledpin, (ssCount == num) ? HIGH : LOW);
            
            if(digitalRead(SIDESWITCH_PIN) != ssState) {
                delay(50);
                if((newSSState = digitalRead(SIDESWITCH_PIN)) != ssState) {
                    ssCount++;
                    ssState = newSSState;
                }
            } else {
                delay(50);
            }
        }

        while(digitalRead(pin)) {}

        digitalWrite(ledpin, LOW);

        return (ssCount == num);
    }

    return false;
}

void read_boot_config()
{
    #ifdef DG_DBG
    const char *funcName = "read_boot_config";
    #endif
    bool writedefault = false, freshFS = false;
    int alienVER = -1, cfgReadCount = 0; r = f;

    // Pre-maturely use on-board buttons and side switch (initialized again later)
    pinMode(TT_IN_PIN, INPUT);
    pinMode(BUTTON1_PIN, INPUT);
    #if CB_VERSION < 4
    pinMode(SIDESWITCH_PIN, INPUT);
    #else
    pinMode(SIDESWITCH_PIN, INPUT_PULLUP);
    #endif
    
    delay(20);


    #ifdef DG_DBG
    Serial.printf("%s: Mounting flash FS... ", funcName);
    #endif

    if(MYNVS.begin()) {

        haveFS = true;

    } else {

        #ifdef DG_DBG
        Serial.print("failed, formatting... ");
        #endif

        haveFS = formatFlashFS(true);
        freshFS = true;

    }

    if(haveFS) {
      
        #ifdef DG_DBG
        Serial.printf("ok.\nFlashFS: %d total, %d used\n", MYNVS.totalBytes(), MYNVS.usedBytes());
        #endif

        removeObsFiles();

        if(MYNVS.exists(cfgName)) {
            File configFile = MYNVS.open(cfgName, "r");
            if(configFile) {
                writedefault = read_settings(configFile, cfgReadCount);
                cfgReadCount++;
                configFile.close();
            } else {
                writedefault = true;
            }
        } else {
            writedefault = true;
        }

        // Write new config file after mounting SD and determining FlashROMode

    } else {

        #ifdef DG_DBG
        Serial.println("failed.");
        #endif
        Serial.println("*** Mounting flash FS failed. Using SD (if available)");

    }

    // Set up SD card
    pinMode(SD_CS_PIN, OUTPUT);
    digitalWrite(SD_CS_PIN, HIGH);
    SPI.begin(SPI_SCK_PIN, SPI_MISO_PIN, SPI_MOSI_PIN);
    delay(20);

    #ifdef DG_DBG
    Serial.printf("%s: Mounting SD... ", funcName);
    #endif

    // Two attemps. Not really a necessity after
    // the SD init changes (jul 2026), but why not.
    if(!(haveSD = SD.begin(SD_CS_PIN, SPI, SD_SPI_FREQ))) {
        delay(20);
        haveSD = SD.begin(SD_CS_PIN, SPI, SD_SPI_FREQ);
    }

    if(haveSD) {
        uint8_t cardType = SD.cardType();
       
        #ifdef DG_DBG
        const char *sdTypes[5] = { "No card", "MMC", "SD", "SDHC", "unknown (SD not usable)" };
        Serial.printf("SD card type: %s\n", sdTypes[cardType > 4 ? 4 : cardType]);
        #endif

        haveSD = ((cardType != CARD_NONE) && (cardType != CARD_UNKNOWN));
    }

    if(haveSD) {
        
        firmware_update();
        
        if(SD.exists("/DG_FLASH_RO") || !haveFS) {
            bool writedefault2 = false;
            FlashROMode = true;
            Serial.println("Flash-RO mode: All settings/states stored on SD. Reloading settings.");
            if(SD.exists(cfgName)) {
                File configFile = SD.open(cfgName, "r");
                if(configFile) {
                    writedefault2 = read_settings(configFile, cfgReadCount);
                    configFile.close();
                } else {
                    writedefault2 = true;
                }
            } else {
                writedefault2 = true;
            }
            if(writedefault2) {
                #ifdef DG_DBG
                Serial.printf("%s: %s\n", funcName, badConfig);
                #endif
                mainConfigHash = 0;
                write_settings();
            }
        }

    } else {
        #ifdef DG_DBG
        Serial.println("no SD card found");
        #endif
    }

    // Check if (current) audio data is installed
    haveSoundPack = soundpack_present(alienVER);

    // Re-format flash FS if either alien VER found, or
    // neither VER nor our config file exist.
    // (Note: LittleFS crashes when flash FS is full.)
    if(!haveSoundPack && haveFS && !FlashROMode) {
        if((alienVER > 0) || 
           (alienVER < 0 && !freshFS && !cfgReadCount)) {
            #ifdef DG_DBG
            Serial.printf("Reformatting. Alien VER: %d, used space %d", alienVER, MYNVS.usedBytes());
            #endif
            writedefault = true;
            formatFlashFS(true);
        }
    }
   
    // Now write new config to flash FS if old one somehow bad
    // Only write this file if FlashROMode is off
    if(haveFS && writedefault && !FlashROMode) {
        #ifdef DG_DBG
        Serial.printf("%s: %s\n", funcName, badConfig);
        #endif
        mainConfigHash = 0;
        write_settings();
    }

    #ifdef SETTINGS_TRANSITION_2
    if(haveSD) {
        for(int i = 0; ; i++) {
            if(!obsFiles[i]) break;
            deleteFileFromSD(obsFiles[i]);
        }
    }
    #endif

    // Determine if secondary settings are to be stored on SD
    configOnSD = (haveSD && ((settings.CfgOnSD[0] != '0') || FlashROMode));
    
    // Load secondary config file
    if(loadConfigFile(secCfgName, (uint8_t *)&secSettings, sizeof(secSettings), secSetValidBytes)) {
        secSettingsHash = calcHash((uint8_t *)&secSettings, sizeof(secSettings));
    }

    // Load tertiary config file (SD only)
    if(haveSD) {
        if(loadConfigFile(terCfgName, (uint8_t *)&terSettings, sizeof(terSettings), terSetValidBytes, 1)) {
            terSettingsHash = calcHash((uint8_t *)&terSettings, sizeof(terSettings));
        }
    }

    // Load car mode
    if(*settings.cm_ssid) {
        loadCarMode();
    }

    loadUpdAvail();
    updateConfigPortalUpdValues();
    
    // Check if SD contains our default sound files
    if(haveSD && (haveFS || FlashROMode)) {
        newSPAvail = check_for_new_sp();
    }

    for(int i = 0; i < MAX_SIM_UPLOADS; t = s, i++) {
        uploadFileNames[i] = uploadRealFileNames[i] = NULL;
    }

    if(digitalRead(TT_IN_PIN)) {
        // Allow user to delete static IP data by holding time travel
        // while booting and switching side switch twice within 10 seconds
        if(checkforReset(TT_IN_PIN, 2)) {
            Serial.println("Booting without static IP and without WiFi AP password");
            bootAPwithoutStaticIP = true;
            bootAPwithoutPW = true;
        }
    } else if(digitalRead(BUTTON1_PIN)) {
        // Allow user to restore to factory defaults by holding Button 1
        // while booting and switching side switch 6 times within 10 seconds
        if(checkforReset(BUTTON1_PIN, 6)) {
            Serial.println("Restoring factory defaults");
            resettofactorydefault();
            // no prepareReboot, not initialized yet
            unmount_fs();
            delay(2000);
            esp_restart();
        }
    }
}

/*
 * Load/save/delete settings for static IP configuration
 */

bool loadIpSettings()
{
    memset((void *)&ipsettings, 0, sizeof(ipsettings));

    if(!haveFS && !FlashROMode)
        return false;

    int vb = 0;
    if(loadConfigFile(ipCfgName, (uint8_t *)&ipsettings, sizeof(ipsettings), vb, -1)) {
        #ifdef DG_DBG
        Serial.println("loadIpSettings: Loaded bin settings");
        #endif
        if(*ipsettings.ip) {
            if(checkIPConfig()) {
                ipHash = calcHash((uint8_t *)&ipsettings, sizeof(ipsettings));
                return true;
            } else {
                #ifdef DG_DBG
                Serial.println("loadIpSettings: IP settings invalid; deleting file");
                #endif
                memset((void *)&ipsettings, 0, sizeof(ipsettings));
                deleteIpSettings();
            }
        }
    }

    ipHash = 0;
    return false;
}

void writeIpSettings()
{
    if(!haveFS && !FlashROMode)
        return;

    if(!*ipsettings.ip)
        return;

    uint32_t nh = calcHash((uint8_t *)&ipsettings, sizeof(ipsettings));
    
    if(ipHash) {
        if(nh == ipHash) {
            #ifdef DG_DBG
            Serial.printf("writeIpSettings: Not writing, hash identical (%x)\n", ipHash);
            #endif
            return;
        }
    }

    ipHash = nh;
    
    saveConfigFile(ipCfgName, (uint8_t *)&ipsettings, sizeof(ipsettings), -1);
}

void deleteIpSettings()
{
    #ifdef DG_DBG
    Serial.println("deleteIpSettings: Deleting ip config");
    #endif

    ipHash = 0;

    if(FlashROMode) {
        deleteFileFromSD(ipCfgName);
    } else if(haveFS) {
        deleteFileFromFS(ipCfgName);
    }
}

/*
 * File upload helpers
 */

static char *allocateUploadFileName(const char *fn, int idx)
{
    if(uploadFileNames[idx]) {
        free(uploadFileNames[idx]);
    }
    if(uploadRealFileNames[idx]) {
        free(uploadRealFileNames[idx]);
    }
    uploadFileNames[idx] = uploadRealFileNames[idx] = NULL;

    if(!strlen(fn))
        return NULL;
  
    if(!(uploadFileNames[idx] = (char *)malloc(strlen(fn)+4)))
        return NULL;

    if(!(uploadRealFileNames[idx] = (char *)malloc(strlen(fn)+4))) {
        free(uploadFileNames[idx]);
        uploadFileNames[idx] = NULL;
        return NULL;
    }

    return uploadRealFileNames[idx];
}

bool openUploadFile(String& fn, File& file, int idx, bool haveAC, int& opType, int& errNo)
{
    char *uploadFileName = NULL;
    bool ret = false;
    
    if(haveSD) {

        errNo = 0;
        opType = 0;  // 0=normal, 1=AC, -1=deletion

        if(!(uploadFileName = allocateUploadFileName(fn.c_str(), idx))) {
            errNo = UPL_MEMERR;
            return false;
        }
        strcpy(uploadFileNames[idx], fn.c_str());
        
        strcpy(uploadFileName, "/-");

        if(fn.length() > 4 && fn.endsWith(".mp3")) {

            strcat(uploadFileName, fn.c_str());

            if((strlen(uploadFileName) > 9) &&
               (strstr(uploadFileName, "/-delete-") == uploadFileName)) {

                uploadFileName[8] = '/';
                deleteFileFromSD(uploadFileName+8);
                opType = -1;
                
            }

        } else if(fn.endsWith(".bin")) {

            if(!haveAC) {
                strcat(uploadFileName, CONFN+1);  // Skip '/', already there
                opType = 1;
            } else {
                errNo = UPL_DPLBIN;
                opType = -1;
            }

        } else {

            errNo = UPL_UNKNOWN;
            opType = -1;
            // ret must be false!

        }

        if(opType >= 0) {
            if((file = SD.open(uploadFileName, FILE_WRITE))) {
                ret = true;
            } else {
                errNo = UPL_OPENERR;
            }
        }

    } else {
      
        errNo = UPL_NOSDERR;
        
    }

    return ret;
}

size_t writeACFile(File& file, uint8_t *buf, size_t len)
{
    return file.write(buf, len);
}

void closeACFile(File& file)
{
    file.close();
}

void removeACFile(int idx)
{
    if(haveSD) {
        if(uploadRealFileNames[idx]) {
            deleteFileFromSD(uploadRealFileNames[idx]);
        }
    }
}

int getUploadFileNameLen(int idx)
{
    if(idx >= MAX_SIM_UPLOADS) return 0; 
    if(!uploadFileNames[idx]) return 0;
    return strlen(uploadFileNames[idx]);
}

char *getUploadFileName(int idx)
{
    if(idx >= MAX_SIM_UPLOADS) return NULL; 
    return uploadFileNames[idx];
}

void freeUploadFileNames()
{
    for(int i = 0; i < MAX_SIM_UPLOADS; i++) {
        if(uploadFileNames[i]) {
            free(uploadFileNames[i]);
            uploadFileNames[i] = NULL;
        }
        if(uploadRealFileNames[i]) {
            free(uploadRealFileNames[i]);
            uploadRealFileNames[i] = NULL;
        }
    }
}

void renameUploadFile(int idx)
{
    char *uploadFileName = uploadRealFileNames[idx];
    
    if(haveSD && uploadFileName) {

        char *t = (char *)malloc(strlen(uploadFileName)+4);
        t[0] = uploadFileName[0];
        t[1] = 0;
        strcat(t, uploadFileName+2);
        
        deleteFileFromSD(t);
        
        SD.rename(uploadFileName, t);

        // Real name is now changed
        strcpy(uploadFileName, t);
        
        free(t);
    }
}
