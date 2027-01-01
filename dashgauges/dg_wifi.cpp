/*
 * -------------------------------------------------------------------
 * Dash Gauges Panel
 * (C) 2023-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Dash-Gauges
 * https://dg.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * WiFi and Web Portal handling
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

#include "src/WiFiManager/WiFiManager.h"

#include "dg_audio.h"
#include "dg_config.h"
#include "dg_wifi.h"
#include "dg_main.h"
#ifdef HAVE_MQTT
#include "mqtt.h"
#endif
#include "dgdisplay.h"

#define STRLEN(x) (sizeof(x)-1)

WiFiManager wm;
bool wifiSetupDone = false;

#ifdef HAVE_MQTT
WiFiClient mqttWClient;
PubSubClient mqttClient(mqttWClient);
#endif

#define CFMAGIC "DGCF"

bool gaugeTypeLocked = true;

static const char R_updateacdone[] = "/uac";

static const char acul_part1[]  = "</style>";
static const char acul_part3[]  = "</head><body><div id='wrap'><h1 id='h1'>";
static const char acul_part5[]  = "</h1><h3 id='h3'>File upload</h3><div class='msg";
static const char acul_part7[]  = " S' id='lc'><strong>Upload successful.</strong><br/>Device rebooting.";
static const char acul_part7a[] = "<br>Installation will proceed after reboot.";
static const char acul_part71[] = " D'><strong>Upload failed.</strong><br>";
static const char acul_part8[]  = "</div></div></body></html>";
static const char * const acul_errs[]  = { 
    "Can't open file on SD",
    "No SD card found",
    "Write error",
    "Bad file",
    "Not enough memory",
    "Unrecognized type",
    "Extraneous .bin file"
};

static const char tcdList[] = "<datalist id='tcda'><option value='TCD-AP%s'></option></datalist><datalist id='hnl'><option value='" DEF_HOSTNAME "'></option></datalist>";

static const char tcdSSID0[] = "<div style='margin:0 0 10px 0;padding:0;font-size:80%'>";
static const char tcdSSIDp[] = "%sSSID of currently connected TCD is <b>TCD-AP%s</b></div>";
static const char tcdSSIDq[] = "%sCurrently connected TCD has %s password configured</div>";
static const char tcdAPPW1[] = "no";
static const char tcdAPPW2[] = "a";

static const char * const apChannelCustHTMLSrc[14] = {
    "'>WiFi channel",
    "apchnl",
    ">Random%s1'",
    ">1%s2'",
    ">2%s3'",
    ">3%s4'",
    ">4%s5'",
    ">5%s6'",
    ">6%s7'",
    ">7%s8'",
    ">8%s9'",
    ">9%s10'",
    ">10%s11'",
    ">11%s"
};

static const char * const musFoldCustHTMLSrc[12] = {
    "'>Music folder",
    "mfol",
    ">0%s%s1'",
    ">1%s%s2'",
    ">2%s%s3'",
    ">3%s%s4'",
    ">4%s%s5'",
    ">5%s%s6'",
    ">6%s%s7'",
    ">7%s%s8'",
    ">8%s%s9'",
    ">9%s%s"
};

static const char * const musFoldStates[6] = {
    " No SD card",
    " Not a folder",
    " No audio files",
    "", // (Needs processing)",
    " Not found",
    ""
};

static const char * const dsttoutCustHTMLSrc[5] = {
    "",
    "\"Door 2\" pin</legend>",
    "dstto",
    "is connected to door switch",
    "signals a time travel"
};

static const char gaTyCustHTML1[] = "gaty";
static const char gaTyCustHTML1a[] = "'>";
static const char gaTyCustHTML1b[] = "</label><select class='sel0' value='";
static const char gaTyCustHTML2[] = "' name='gaty";
static const char gaTyCustHTML2a[] = "' id='gaty";
static const char gaTyCustHTML2b[] = "' autocomplete='off'";
static const char gaTyCustHTML3[] = ">";
static const char gaTyCustHTMLE[] = "</select></div>";
static const char gaTyOptP1[] = "<option value='";
static const char gaTyOptP2[] = "'>";
static const char gaTyOptP3[] = "</option>";

#ifdef HAVE_MQTT
static const char * const mqttpCustHTMLSrc[4] = {
    "'>Protocol version",
    "mprot",
    ">3.1.1%s1'",
    ">5.0%s"
};
static const char mqttMsgDisabled[] = "Disabled";
static const char mqttMsgResolvErr[] = "DNS lookup error";
static const char mqttMsgConnecting[] = "Connecting...";
static const char mqttMsgTimeout[] = "Connection time-out";
static const char mqttMsgFailed[] = "Connection failed";
static const char mqttMsgDisconnected[] = "Disconnected";
static const char mqttMsgConnected[] = "Connected";
static const char mqttMsgBadProtocol[] = "Protocol error";
static const char mqttMsgUnavailable[] = "Server unavailable/busy";
static const char mqttMsgBadCred[] = "Login failed";
static const char mqttMsgGenError[] = "Error";
#endif

static const char *wmBuildTCDAPList(const char *dest, int op);
static const char *wmBuildTCDSSID(const char *dest, int op);
static const char *wmBuildTCDPW(const char *dest, int op);
static const char *wmBuildApChnl(const char *dest, int op);
static const char *wmBuildBestApChnl(const char *dest, int op);

static const char *wmBuildMusicFolder(const char *dest, int op);
static const char *wmBuildgaugeA(const char *dest, int op);
static const char *wmBuildgaugeB(const char *dest, int op);
static const char *wmBuildgaugeC(const char *dest, int op);
static const char *wmBuildgaugeLocked(const char *dest, int op);
static const char *wmBuildHaveSD(const char *dest, int op);

static const char *wmBuildDsTTOUT(const char *dest, int op);

#ifdef HAVE_MQTT
static const char *wmBuildMQTTprot(const char *dest, int op);
static const char *wmBuildMQTTstate(const char *dest, int op);
#endif

static const char gaTyLockedHintHTML[] = "<span style='white-space:normal;font-size:80%'>To unlock, hold time travel button for 5 seconds, then reload page.</span>";

static const char custHTMLHdr1[] = "<div class='cmp0";
static const char custHTMLHdrI[] = " in";
static const char custHTMLHdr2[] = "'><label class='mp0' for='";
static const char custHTMLSHdr[] = "</label><select class='sel0' value='";
static const char osde[] = "</option></select></div>";
static const char ooe[]  = "</option><option value='";
static const char custHTMLSel[] = " selected";
static const char custHTMLSelFmt[] = "' name='%s' id='%s' autocomplete='off'><option value='0'";
static const char col_g[] = "609b71";
static const char col_r[] = "dc3630";
static const char col_gr[] = "777";
static const char rad0[] = "<div class='cmp0'><fieldset class='%s' style='border:none;padding:0;'><legend style='padding:0;margin-bottom:2px'>";
static const char rad1[] = "<input type='radio' id='%s%d' name='%s' value='%d'%s style='margin:5px 5px 5px 17px'><label class='mp0' for='%s%d'>%s</label><br>";
static const char radchk[] = " checked";
static const char rad99[] = "</fieldset></div>";

// double-% since this goes through sprintf!
static const char bannerStart[] = "<div class='c' style='background-color:#";
static const char bannerMid[] = ";color:#fff;font-size:80%;border-radius:5px'>";

static const char bestAP[]   = "%s%s%sProposed channel at current location: %d<br>%s(Non-WiFi devices not taken into account)</div>";
static const char badWiFi[]  = "<br><i>Operating in AP mode not recommended</i>";

static const char bannerGen[] = "%s%s%s%s</div>";
static const char haveNoSD[] = "<i>No SD card present</i>";

#ifdef HAVE_MQTT
static const char mqttStatus[] = "%s%s%s%s%s (%d)</div>";
#endif

// WiFi Configuration
// If first parameter does not have SECTS or SECTS_HEAD set, the WiFi Connection settings section will be left open
static WiFiManagerParameter custom_wifiConRetries("Connection attempts (1-10)", settings.wifiConRetries, 2, "type='number' min='1' max='10'");
static WiFiManagerParameter custom_asel(wmBuildTCDAPList);

static WiFiManagerParameter custom_hostName("Hostname<br><span>Your Dash Gauges' ID on the network.<br>This ID determines the Web Portal URL: http://<i>hostname</i>.local<br>Valid characters: a-z/0-9/-</span>", settings.hostName, 31, "pattern='[A-Za-z0-9\\-]+' placeholder='" DEF_HOSTNAME "' list='hnl'", WFM_LABEL_BEFORE|WFM_SECTS);

static WiFiManagerParameter custom_sectstart_cm("Car Mode settings", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_cmhint("<div style='margin:0 0 10px 0;padding:0;font-size:80%;white-space:break-spaces;'>In Car Mode, the device connects to the TCD's access point instead of the WiFi network configured above.</div>");
static WiFiManagerParameter custom_ssidcm("Network name (SSID) of TCD-AP", settings.cm_ssid, 13, "pattern='[A-Za-z0-9\\-]+' placeholder='Example: TCD-AP' list='tcda'");
static WiFiManagerParameter custom_tcdssid(wmBuildTCDSSID);
static WiFiManagerParameter custom_passcm("Password for TCD-AP", settings.cm_pass, 8, "minlength='8' pattern='[A-Za-z0-9\\-]+'");
static WiFiManagerParameter custom_tcdpw(wmBuildTCDPW);
static WiFiManagerParameter custom_bssidcm("TCD-AP BSSID<br><span>Will be filled out automatically after first connect if left empty.</span>", settings.cm_bssid, 17, "pattern='^([0-9A-Fa-f]{2}[:]){5}([0-9A-Fa-f]{2})$' placeholder='XX:XX:XX:XX:XX:XX'");
static WiFiManagerParameter custom_ecm("Enable Car Mode now", settings.ecmKludge, "", WFM_LABEL_AFTER|WFM_IS_CHKBOX);

static WiFiManagerParameter custom_sectstart_ap("Access Point mode (DG-AP) settings", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_sysID("Network name (SSID) appendix<br><span>Will be appended to \"DG-AP\" [a-z/0-9/-]</span>", settings.systemID, 7, "pattern='[A-Za-z0-9\\-]+'");
static WiFiManagerParameter custom_appw("Password<br><span>Password to protect DG-AP. Empty or 8 characters [a-z/0-9/-]</span>", settings.appw, 8, "minlength='8' pattern='[A-Za-z0-9\\-]+'");
static WiFiManagerParameter custom_apch(wmBuildApChnl);
static WiFiManagerParameter custom_bapch(wmBuildBestApChnl);
static WiFiManagerParameter custom_wifiAPOffDelay("Power save timer<br><span>(10-99[minutes]; 0=off)</span>", settings.wifiAPOffDelay, 2, "type='number' min='0' max='99' title='WiFi-AP will be shut down after chosen period. 0 means never.'");
static WiFiManagerParameter custom_wifihint("<span style='white-space:normal;font-size:80%'>Press Button 1 to re-enable Wifi when in power save mode</span>", WFM_FOOT);

// Settings

static WiFiManagerParameter custom_hsel("<datalist id='tcdh'><option value='timecircuits'></option></datalist>");

static WiFiManagerParameter custom_aRef("Auto-refill timer (1-360[seconds]; 0=never)", settings.autoRefill, 3, "type='number' min='0' max='360' autocomplete='off'", WFM_LABEL_BEFORE|WFM_SECTS_HEAD);
static WiFiManagerParameter custom_aMut("Timer to mute 'empty' alarm (1-360[seconds]; 0=never)", settings.autoMute, 3, "type='number' min='0' max='360' autocomplete='off'");
static WiFiManagerParameter custom_ssDelay("Screen saver timer (1-999[minutes]; 0=off)", settings.ssTimer, 3, "type='number' min='0' max='999' autocomplete='off'");

static WiFiManagerParameter custom_sectstart_ag("Analog gauges setup", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_lIdle("'Primary' full percentage (1-100; 0=use default)", settings.lIdle, 3, "type='number' min='0' max='100' autocomplete='off'");
static WiFiManagerParameter custom_cIdle("'Percent Power' full percentage (1-100; 0=use default)", settings.cIdle, 3, "type='number' min='0' max='100' autocomplete='off'");
static WiFiManagerParameter custom_rIdle("'Roentgens' full percentage (1-100; 0=use default)", settings.rIdle, 3, "type='number' min='0' max='100' autocomplete='off'");
static WiFiManagerParameter custom_lEmpty("'Primary' empty percentage (0-100)", settings.lEmpty, 3, "type='number' min='0' max='100' autocomplete='off'");
static WiFiManagerParameter custom_cEmpty("'Percent Power' empty percentage (0-100)", settings.cEmpty, 3, "type='number' min='0' max='100' autocomplete='off'");
static WiFiManagerParameter custom_rEmpty("'Roentgens' empty percentage (0-100)", settings.rEmpty, 3, "type='number' min='0' max='100' autocomplete='off'");
static WiFiManagerParameter custom_drPri("Slowly drain Primary during time travel", settings.drPri, "title='Check to to slowly drain meter during time travel.' class='mt5' style='margin-bottom:15px;'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_drPPo("Slowly drain Percent Power during time travel", settings.drPPo, "title='Check to to slowly drain meter during time travel.' class='mt5' style='margin-bottom:15px;'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_drRoe("Slowly drain Roentgens during time travel", settings.drRoe, "title='Check to to slowly drain meter during time travel.' class='mt5'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);

static WiFiManagerParameter custom_sectstart_dg("Digital/Legacy gauges setup", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_lTh("'Primary' empty threshold (0-99)", settings.lThreshold, 2, "type='number' min='0' max='99' autocomplete='off'");
static WiFiManagerParameter custom_cTh("'Percent Power' empty threshold (0-99)", settings.cThreshold, 2, "type='number' min='0' max='99' autocomplete='off'");
static WiFiManagerParameter custom_rTh("'Roentgens' empty threshold (0-99)", settings.rThreshold, 2, "type='number' min='0' max='99' autocomplete='off'");
static WiFiManagerParameter custom_rHint("<div style='margin:0;padding:0;font-size:80%;white-space:break-spaces;'>Output is shared among digital gauges. First applicable has priority.</div>");

static WiFiManagerParameter custom_Vol("Volume level (0-20)", settings.Vol, 2, "type='number' min='0' max='20' autocomplete='off'", WFM_LABEL_BEFORE|WFM_SECTS);

static WiFiManagerParameter custom_sectstart_mp("MusicPlayer", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_musicFolder(wmBuildMusicFolder);
static WiFiManagerParameter custom_shuffle("Shuffle mode enabled", settings.shuffle, "class='mt5'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);

static WiFiManagerParameter custom_sectstart_nw("Wireless communication (BTTF-Network)", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_tcdIP("Hostname of TCD", settings.tcdIP, 31, "pattern='(^((25[0-5]|(2[0-4]|1\\d|[1-9]|)\\d)\\.?\\b){4}$)|([A-Za-z0-9\\-]+)' placeholder='Example: timecircuits' list='tcdh'");
static WiFiManagerParameter custom_uFPO("Follow TCD fake power", settings.useFPO, "", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_uNM("Follow TCD night-mode<br><span>If checked, the Screen Saver will activate when TCD is in night-mode.</span>", settings.useNM, "class='mb0'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_playALSnd("Play sound on TCD alarm", settings.playALsnd, "title='Check to have the device play a sound when the TCD alarm sounds.' class='mb0'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_SEA("Suppress/Delay 'empty' alarm after time-travel<br><span>If checked, the alarm will only sound after a fake power cycle or a delay<span>", settings.SEA, "class='mb10'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_SEAD("Delay (1-360[seconds]; 0=never):", settings.SEAdelay, 3, "style='width:initial' type='number' min='0' max='360' autocomplete='off'", WFM_IND_LBL|WFM_LABEL_BFR_NBR);

static WiFiManagerParameter custom_TCDpresent("TCD is connected to Dash Gauges by wire<br><span>Check this if the devices are to communicate by wire instead of wirelessly.</span>", settings.TCDpresent, "class='mt5'", WFM_LABEL_AFTER|WFM_IS_CHKBOX|WFM_SECTS);
static WiFiManagerParameter custom_noETTOL("TCD signals Time Travel without 5s lead", settings.noETTOLead, "class='in'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);

static WiFiManagerParameter custom_haveSD(wmBuildHaveSD, WFM_SECTS);
static WiFiManagerParameter custom_CfgOnSD("Save secondary settings on SD<br><span>Check this to avoid flash wear</span>", settings.CfgOnSD, "class='mt5'", WFM_LABEL_AFTER|WFM_IS_CHKBOX|WFM_CHK_NO_SAVE);
static WiFiManagerParameter custom_upd("Show update notifications on power-up", settings.upd, "", WFM_LABEL_AFTER|WFM_IS_CHKBOX);

#ifdef HAVE_DOORSWITCH
static WiFiManagerParameter custom_sectstart_ds("Door sound playback", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_dsO("Play door sound only when TCD is fake-off", settings.dsPlayO, "title='Check to play door sound only when the TCD is fake-powered down' class='mt5'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_dsTCD("Play door sound through TCD", settings.dsPlayTCD, "title='Check to play door sound on the TCD (line-out stereo recommended). If unchecked, sound is played locally.'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_dsTCDO("Only when TCD is fake-off", settings.dsPlayTCDO, "title='Check to play door sound on the TCD only when TCD is fake-powered down; sound will be played locally otherwise.' class='mt5 in'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_dsTCDS("Enable panning", settings.dsPlayTCDS, "title='Check to use left channel for left door, and vice versa. If unchecked, sound is played on both channels.' class='mt5 in'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
#endif

#ifdef HAVE_DOORSWITCH
static WiFiManagerParameter custom_sectstart_dsw("Door switches", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_dsPlay("Enable use of door switches<br><span>If switches are enabled, door sound commands from Dash Board and MQTT are ignored</span>", settings.dsPlay, "title='Check to play a sound when door switch changes state' class='mt5'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_dsCOnC("Switch closes when door is closed", settings.dsCOnC, "title='If unchecked, switch assumed to open when door is closed' class='in'", WFM_LABEL_AFTER|WFM_IS_CHKBOX);
static WiFiManagerParameter custom_dsDelay("Delay for 'open' (0-5000[ms])", settings.dsDelay, 4, "style='width:initial;margin:5px 0 1px 0;' type='number' min='0' max='5000'", WFM_IND_LBL|WFM_LABEL_BFR_NBR);
static WiFiManagerParameter custom_dsDelayC("Delay for 'close' (0-5000[ms])", settings.dsDelayC, 4, "style='width:initial;margin:1px 0 5px 0;' type='number' min='0' max='5000'", WFM_IND_LBL|WFM_LABEL_BFR_NBR);
static WiFiManagerParameter custom_dsTTout(wmBuildDsTTOUT);
#endif

static WiFiManagerParameter custom_sectstart_gt("Gauge Hardware", WFM_SECTS|WFM_HL);
static WiFiManagerParameter custom_gaugeIDA(wmBuildgaugeA);
static WiFiManagerParameter custom_gaugeIDB(wmBuildgaugeB);
static WiFiManagerParameter custom_gaugeIDC(wmBuildgaugeC);
static WiFiManagerParameter custom_gaugeTypeLocked(wmBuildgaugeLocked, WFM_FOOT);

#ifdef HAVE_MQTT
static WiFiManagerParameter custom_useMQTT("Home Assistant support (MQTT)", settings.useMQTT, "class='mt5 mb10'", WFM_LABEL_AFTER|WFM_IS_CHKBOX|WFM_SECTS_HEAD);
static WiFiManagerParameter custom_state(wmBuildMQTTstate);
static WiFiManagerParameter custom_mqttServer("Broker IP[:port] or domain[:port]", settings.mqttServer, 79, "pattern='[a-zA-Z0-9\\.:\\-]+' placeholder='Example: 192.168.1.5'");
static WiFiManagerParameter custom_mqttVers(wmBuildMQTTprot);
static WiFiManagerParameter custom_mqttUser("User[:Password]", settings.mqttUser, 63, "placeholder='Example: ronald:mySecret'", WFM_LABEL_BEFORE);
static WiFiManagerParameter custom_pubMP("Publish Music Player status to <i>bttf/dg/mpstatus</i>", settings.pubMP, "class='mt5'", WFM_LABEL_AFTER|WFM_IS_CHKBOX|WFM_SECTS|WFM_FOOT);
#endif // HAVEMQTT

static const int8_t wifiMenu[] = {
    WM_MENU_DASH,
    WM_MENU_SEP_F,
    WM_MENU_WIFI,
    WM_MENU_PARAM,
    #ifdef HAVE_MQTT
    WM_MENU_PARAM2,
    #endif
    WM_MENU_SEP_F,
    WM_MENU_UPDATE,
    WM_MENU_CUSTOM,
    WM_MENU_END
};
#define TC_MENUSIZE (sizeof(wifiMenu) / sizeof(wifiMenu[0]))

#define AA_TITLE "Dash Gauges"
#define AA_ICON "iVBORw0KGgoAAAANSUhEUgAAABAAAAAQBAMAAADt3eJSAAAAD1BMVEUAAACOkJHMy8f////jAAAaAkeAAAAANUlEQVQI12NQggIGRUEwEEJiMIABkMFsbOJsbIDCYDY2hjAMYAxjZhjDAMiAa8fDQNgFdwYAnxgL08XYZH4AAAAASUVORK5CYII="
#define AA_CONTAINER "DGA"
#define UNI_VERSION DG_VERSION 
#define UNI_VERSION_EXTRA DG_VERSION_EXTRA
#define WEBHOME "dg"
#define CURRVERSION DG_VERSION
static const char apName[] = "DG-AP";

static const char myTitle[] = AA_TITLE;
static const char myHead[]  = "<link rel='icon' type='image/png' href='data:image/png;base64," AA_ICON "'><script>window.onload=function(){xxx='" AA_TITLE "';yyy='?';wr=ge('wrap');if(wr){aa=ge('h3');if(aa){yyy=aa.innerHTML;aa.remove();dlel('h1')}zz=(Math.random()>0.8);dd=document.createElement('div');dd.classList.add('tpm0');dd.innerHTML='<div class=\"tpm\" onClick=\"shsp(1);window.location=\\'/\\'\"><div class=\"tpm2\"><img id=\"spi\" src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAEAAAABAAQMAAACQp+OdAAAABlBMVEUAAABKnW0vhlhrAAAAAXRSTlMAQObYZgAAA'+(zz?'GBJREFUKM990aEVgCAABmF9BiIjsIIbsJYNRmMURiASePwSDPD0vPT12347GRejIfaOOIQwigSrRHDKBK9CCKoEqQF2qQMOSQAzEL9hB9ICNyMv8DPKgjCjLtAD+AV4dQM7O4VX9m1RYAAAAABJRU5ErkJggg==':'HtJREFUKM990bENwyAUBuFnuXDpNh0rZIBIrJUqMBqjMAIlBeIihQIF/fZVX39229PscYG32esCzeyjsXUzNHZsI0ocxJ0kcZIOsoQjnxQJT3FUiUD1NAloga6wQQd+4B/7QBQ4BpLAOZAn3IIy4RfUibCgTTDq+peG6AvsL/jPTu1L9wAAAABJRU5ErkJggg==')+'\" class=\"tpm3\"></div><H1 class=\"tpmh1\"'+(zz?' style=\"margin-left:1.4em\"':'')+'>'+xxx+'</H1>'+'<H3 class=\"tpmh3\"'+(zz?' style=\"padding-left:5em\"':'')+'>'+yyy+'</div></div>';wr.insertBefore(dd,wr.firstChild);wr.style.position='relative'}var lc=ge('lc');if(lc){lc.style.transform='rotate('+(358+[0,1,3,4,5][Math.floor(Math.random()*4)])+'deg)'}}</script><style>H1{font-family:Bahnschrift,-apple-system,'Segoe UI Semibold',Roboto,'Helvetica Neue',Arial,Verdana,sans-serif;margin:0;text-align:center;}H3{margin:0 0 5px 0;text-align:center;}input{border:thin inset}em > small{display:inline}form{margin-block-end:0;}.tpm{background-color:#fff;cursor:pointer;border:1px solid black;border-radius:5px;padding:0 0 0 0px;min-width:18em;}.tpm2{position:absolute;top:-0.7em;z-index:130;left:0.7em;}.tpm3{width:4em;height:4em;}.tpmh1{font-variant-caps:all-small-caps;font-weight:normal;margin-left:2.2em;overflow:clip;}.tpmh3{background:#000;font-size:0.6em;color:#ffa;padding-left:7.2em;margin-left:0.5em;margin-right:0.5em;border-radius:5px;overflow:hidden;white-space:nowrap}.tpm0{position:relative;width:20em;padding:5px 0px 5px 0px;margin:0 auto 0 auto;}.cmp0{margin:0;padding:0;}.sel0{font-size:90%;width:auto;margin-left:10px;vertical-align:baseline;}.mt5{margin-top:5px!important}.mb10{margin-bottom:10px!important}.mb0{margin-bottom:0px!important}.mb15{margin-bottom:15px!important}.ss>label span{font-size:80%}</style>";
static const char *myCustMenu = "<a href='https://circuitsetup.us' target=_blank><img style='display:block;margin:10px auto 5px auto;' src='data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAQsAAAAsCAMAAABFVW1aAAAAQlBMVEUAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAACO4fbyAAAAFXRSTlMAgMBAd0Twu98QIDGuY1KekNBwiMxE8vI7AAAG9klEQVRo3uSY3Y7cIAyFA5EQkP9IvP+r1sZn7CFMdrLtZa1qMxBjH744QDq0lke2abjaNMLycGdJHAaz8VwnvZX0MtRLhm+2mOPLkrpmFsMNWG6UvLw7g1c2ZcjgToSFTRDqRFipFlztdUVsuyTwBea0y7zDJoHEPEiuobZqavoxiseCVh27cgyLWV42VtdT7npuWHpTogPi+iYmLtCLWUGZKSpbZl+IZW4Rui3RJgFhR3rKAt4WKEw18XsggXDyeHFMdez2I4vjIQvFBlve9W7GYtTwDYscNAg8EMNZ1scsIAaBAHuIBbZLgwZi+gtdpBF+ZFHyYxZwtYa3WMriKLChYbEVmNSF9+wXRVl0Dq2WRXRsth403l4yOuchZuHrtvOEEw9nJLM4OvwlW68sNseWZfonfDN1QcDYKOF4bg/qGt2Ocb7eidSYXyxyVUSBkNyx0fMP7OTmEuAoOifkFlapYSH9rcGbgUcNtMgUZ4FwSmuvjl4QU2MGi+3KAqiFxSEZNFWnRKojBQRExSOVa5XpErQuknyACa9hcjqFbM8BL/v4lAUiI1ASgSRpQ6a9ehzcRyY6wSLcs2DLj1igCx4zTR85WmWjhu9YnJaVuyEeAcdfsdiKFRgEJsmAgbiH+fkXdUq5/sji/C0LTPOWxfmZxdyw0IBWF9NjFpGiNXWxGMy5VsRETf7juZdvSakQ/nsWPpT5X1ns+pREQ1g/sWDfexYzx7iwCJ5subKIsnatGuhkjGBhWblJfY49bYc4SrywODjJVINFEpE6FqZEWWS8h/07kqJVJXY2n1+qOMguAyjv+JFFlPV3+7inuisLdCOQbkFXFpGaRIlxICFLd4St21PtWEb/ehamBPvIVt6X/YS1s94JHOVyvgh2dGBPPV/sysJ2OlhIv2ARJwTCXHoWnjnRL8o52ilqouY9i1TK/JWFnWHsMZ7qxalsiqeGNxZ2HD37ukCIPDxjEbwvoG/Hzp7FRkPnEqk+/KnvtadmvGfB1fudBX43j9G85qQsyKaj3r+wGPJcG7lnEXyUeE/Xzux1hfKcrGMhl9mTsy9HnTzG7tR9u4/wUWX7tnZGj927O4NHH+GqLFAaI1SZjXJe+7B2Tgj4iAVyTQgUpGBtH9GNiUTvPPmNs75lumeRiPHXfQQ7urKYR3g5ZlmysjAYZ8eiCnHqGHQxxib5OxajBFJlryl6dTm4x2FftUz3LCrI7yxW++D1ptcOOS0L7nM9Cxbi4YhaQMCdGumvWEAZcCK1rgUrO0UuIs30I4vlOws74vYshqNdO9nWri4MERzTYbs+wGCOHQvrhXfajIUq28RrBxrq5g68FDZ2+pFFesICpdizkBciKwtPQtLcrRc7DmVg4T2S9idJYxE82269to/YSVeVrdx5MIFgy3+S+ojNmbU/a/lJvxh7FqYELFCKn1hkcQBYWWj1P098NVbAuwWWPJi9xXhJWhYwf2EBm6/fqcPRbHiMCGUDyZqp31OtyM6ehSkBi+ZTCtZ/pzIy2P4ufMgWz1iclxVg+QWLYJWYcGadAgaYq0eg/ZLpnkV+wAJfDD2L5oOAqYsdqWGx2LEILOI8NikDXR+z8LueaKBMTzAB86wpPerDXTLdsxiOrywQe/nIIr8vie5gQVWrsaDRtYLnPPxn9ocdOxYAAABAANafv28EGWwYO43fBgAAWDNWszMpCATr0E0Dih6g3v9VV76eBXWdwx5MvjqMTVI/Y2WAZH49crVd0SECh0oGsugxHChntq62F1etx1PKwXOSytI91Neirh8jUFar+eY01f5I8mN+kQwOillVvIjIA9n/q4FDqIBSjqGjTvLGjgUaeEBAg7LDIIwHgeJriuvHiLWP4e401Z7U+JO/nSQjofryRZQN0oNTsIcuFFvgJBsXLNILlKxr9i7kI+oDJak2qua/erhVYdtyqXenqfak2hXGs2RwGBO2glfhYbvJYxewcxf+cgtXX1+6sJDQF664dbFywcBwmurRQQW4XiSzi4zXIdygzKcumln7vEuO4cxkrMm/3egimhk6l/XahRt5XaPRm5OrZ1Jo2ChnyeCsZBO8iyUYEAWnLn4gPsQNE6WR7dZFRxfpznzvouOhi+nkjJm0MlXms2RwkkSy4k0soSVIUN25/LNH9v2eno2qrA97RFNYv+4RYwIenFw9kwpLi1eJc3yMxHvwKiDssIfzIjIja/6QD2rtLx0WoNy7gPC5C68VSBscw2mqPQmZK+tFMhK6V3u1C2Mzq32S53uEu180HS3YGkKCMFhjmedFdVH82kUKbBYiHMNpqj2pW3C7Sj6cxLgaDS/Cxg/i6z2iowuJn/NDAmnLPC/MudvXLrAYGdxmOl3V1j8qeZN8OGn3zP/BH6Wx/qV3/+q3AAAAAElFTkSuQmCC'></a><div style='font-size:0.75em;line-height:1.2em;font-weight:bold;text-align:center;text-transform:uppercase'>" UNI_VERSION " (" UNI_VERSION_EXTRA ")<br>Powered by <a href='https://out-a-ti.me' target=_blank>A10001986</a> <a href='https://" WEBHOME ".out-a-ti.me' target=_blank>[Home/Updates]</a></div>";
static const char r_link[]  = WEBHOME "r.out-a-ti.me";

static const struct dashBoard myDB[] = {
    { "Timetravel",     0, 0 },
    { "Action",       254, 0 },
    { "Empty",          1, 0 },
    { "Refill",         2, 0 },
    { "Volume",       255, 0 },
    { "-",             16, 0 },
    { "+",             15, 0 },
    { "Music Player", 255, 0 },
    { "Stop",           6, 0 },
    { "Play",           5, 0 },
    { "Prev",           8, 0 },
    { "Next",           7, 0 },
    { "Shuffle Off",    4, 0 },
    { "Shuffle On",     3, 0 },
    { "Music Folder", 255, 0 },
    { "0",              9 + (0x80 << 8), WM_DB_FLG_CB },
    { "5",              9 + (0x85 << 8), WM_DB_FLG_CB },
    { "1",              9 + (0x81 << 8), WM_DB_FLG_CB },
    { "6",              9 + (0x86 << 8), WM_DB_FLG_CB },
    { "2",              9 + (0x82 << 8), WM_DB_FLG_CB },
    { "7",              9 + (0x87 << 8), WM_DB_FLG_CB },
    { "3",              9 + (0x83 << 8), WM_DB_FLG_CB },
    { "8",              9 + (0x88 << 8), WM_DB_FLG_CB },
    { "4",              9 + (0x84 << 8), WM_DB_FLG_CB },
    { "9",              9 + (0x89 << 8), WM_DB_FLG_CB },
    { "Key Sounds",   255, 0 },
    { "Key 1",         12 + (0x81 << 8), WM_DB_FLG_CB },
    { "Key 6",         12 + (0x86 << 8), WM_DB_FLG_CB },
    { "Key 2",         12 + (0x82 << 8), WM_DB_FLG_CB },
    { "Key 7",         12 + (0x87 << 8), WM_DB_FLG_CB },
    { "Key 3",         12 + (0x83 << 8), WM_DB_FLG_CB },
    { "Key 8",         12 + (0x88 << 8), WM_DB_FLG_CB },
    { "Key 4",         12 + (0x84 << 8), WM_DB_FLG_CB },
    { "Key 9",         12 + (0x89 << 8), WM_DB_FLG_CB },
    { "Key 5",         12 + (0x85 << 8), WM_DB_FLG_CB },
    { "Stop",          13, 0 },
    #ifdef HAVE_DOORSWITCH
    { "Door Sound",   255 },
    { "Close L",       10 + 0x80 + ('L' << 8), WM_DB_FLG_CB },
    { "Close R",       10 + 0x80 + ('R' << 8), WM_DB_FLG_CB },
    { "Open L",        11 + 0x80 + ('L' << 8), WM_DB_FLG_CB },
    { "Open R",        11 + 0x80 + ('R' << 8), WM_DB_FLG_CB },
    { "Close",         10, WM_DB_FLG_CB },
    { "Open",          11, WM_DB_FLG_CB },
    #endif
    { NULL, 0, 0 }
};

static char newversion[8];
static unsigned long lastUpdateCheck = 0;
static unsigned long lastUpdateLiveCheck = 0;

#define WLA_IP           1
#define WLA_DEL_IP       2
#define WLA_WIFI         4
#define WLA_SET1         8
#define WLA_SET1_B          3
#define WLA_SET2        16
#define WLA_SET2_B          4
#define WLA_SET3        32
#define WLA_SET3_B          5
#define WLA_SET_CM      64
#define WLA_SET_CM_ON  128
#define WLA_SET        (WLA_WIFI|WLA_SET1|WLA_SET2|WLA_SET3)
#define WLA_ANY        (WLA_IP|WLA_DEL_IP|WLA_SET)
static uint32_t wifiLoopSaveAction = 0;

bool carMode                  = false;
static bool wifiHaveSTAConf   = false;
static bool connectedToTCDAP  = false;

bool bootAPwithoutStaticIP = false;
bool bootAPwithoutPW = false;

// WiFi power management in AP mode
bool          wifiInAPMode = false;
bool          wifiAPIsOff = false;
unsigned long wifiAPModeNow;
unsigned long wifiAPOffDelay = 0;     // default: never

// WiFi power management in STA mode
bool          wifiIsOff = false;
unsigned long wifiOnNow = 0;
unsigned long wifiOffDelay     = 0;   // default: never
unsigned long origWiFiOffDelay = 0;

static File acFile;
static bool haveACFile = false;
static bool haveAC = false;
static int  numUploads = 0;
static int  *ACULerr = NULL;
static int  *opType = NULL;

#ifdef HAVE_MQTT
#define       MQTT_SHORT_INT  (30*1000)
#define       MQTT_LONG_INT   (5*60*1000)
static const char    emptyStr[1] = { 0 };
bool                 useMQTT = false;
static char          *mqttUser = (char *)emptyStr;
static char          *mqttPass = (char *)emptyStr;
static char          *mqttServer = (char *)emptyStr;
static unsigned long mqttReconnectNow = 0;
static unsigned long mqttReconnectInt = MQTT_SHORT_INT;
static uint16_t      mqttReconnFails = 0;
static bool          mqttSubAttempted = false;
static bool          mqttOldState = true;
static bool          mqttDoPing = true;
static bool          mqttRestartPing = false;
static bool          mqttPingDone = false;
static unsigned long mqttPingNow = 0;
static unsigned long mqttPingInt = MQTT_SHORT_INT;
static uint16_t      mqttPingsExpired = 0;
bool                 pubMP = false;
#endif

static unsigned int wmLenBuf = 0;

static void wifiConnect(bool deferConfigPortal = false);
static void wifiOff(bool force);

static void checkForUpdate();

static void saveParamsCallback(int);
static void saveWiFiCallback(const char *ssid, const char *pass, const char *bssid);
static void preUpdateCallback();
static void postUpdateCallback(bool);
static void wifiDelayReplacement(unsigned int mydel);
static void gpCallback(int);
static bool preWiFiScanCallback();
static void waitForConnectCallback();
static void setCMCallback(bool enable);
static bool dashBoardCallback(unsigned int);
static int  dashBoardCheckCallback(const struct dashBoard *dbe);

static void updateConfigPortalValues();

static IPAddress stringToIp(char *str);

static void getServerParam(const char *name, char *destBuf, size_t length, int minval, int maxval, int defaultVal);
static bool myisspace(char mychar);
static char *strcpytrim(char* destination, const char* source, bool doFilter = false);
static char *strcpytrimMAC(char* destination, const char* source);
static void mystrcpy(char *sv, WiFiManagerParameter *el);
static void mystrcpyWiFiDelay(char *sv, WiFiManagerParameter *el);
static void evalCB(char *sv, WiFiManagerParameter *el);
static void setCBVal(WiFiManagerParameter *el, char *sv);

static void setupWebServerCallback();
static void handleUploadDone();
static void handleUploading();
static void handleUploadDone();

static bool openDataFileCallback();
static bool writeDataFileCallback(uint8_t *buf, size_t len);
static void closeDataFileCallback(bool del);

#ifdef HAVE_MQTT
static void strcpyutf8(char *dst, const char *src, unsigned int len);
static void mqttPing();
static bool mqttReconnect(bool force = false);
static void mqttLooper();
static void mqttSubscribe();
#endif
static bool mqttCallback(char *topic, byte *payload, unsigned int length);

/*
 * wifi_setup()
 *
 */
void wifi_setup()
{
    int temp;

    WiFiManagerParameter *wifiParmArray[] = {

      &custom_wifiConRetries,
      &custom_asel,

      &custom_hostName,
      
      &custom_sectstart_cm,
      &custom_cmhint,
      &custom_ssidcm,
      &custom_tcdssid,
      &custom_passcm,
      &custom_tcdpw,
      &custom_bssidcm,
      &custom_ecm,

      &custom_sectstart_ap,
      &custom_sysID,
      &custom_appw,
      &custom_apch,
      &custom_bapch,
      &custom_wifiAPOffDelay,
      &custom_wifihint,

      NULL
    };

    WiFiManagerParameter *parmArray[] = {

      &custom_hsel,
      
      &custom_aRef,
      &custom_aMut,
      &custom_ssDelay,
  
      &custom_sectstart_ag,
      &custom_lIdle,
      &custom_lEmpty,
      &custom_drPri,
      &custom_cIdle,
      &custom_cEmpty,
      &custom_drPPo,
      &custom_rIdle,
      &custom_rEmpty,
      &custom_drRoe,
  
      &custom_sectstart_dg,
      &custom_lTh,
      &custom_cTh,
      &custom_rTh,
      &custom_rHint,
  
      &custom_Vol,
  
      &custom_sectstart_mp,
      &custom_musicFolder,
      &custom_shuffle,
     
      &custom_sectstart_nw,
      &custom_tcdIP,
      &custom_uFPO,
      &custom_uNM,
      &custom_playALSnd,
      &custom_SEA,
      &custom_SEAD,
  
      &custom_TCDpresent,
      &custom_noETTOL,
      
      &custom_haveSD,
      &custom_CfgOnSD,
      &custom_upd,
  
      #ifdef HAVE_DOORSWITCH
      &custom_sectstart_ds,
      &custom_dsO,
      &custom_dsTCD,
      &custom_dsTCDO,
      &custom_dsTCDS,
      #endif

      #ifdef HAVE_DOORSWITCH
      &custom_sectstart_dsw,
      &custom_dsPlay,
      &custom_dsCOnC,
      &custom_dsDelay,
      &custom_dsDelayC,
      &custom_dsTTout,
      #endif

      &custom_sectstart_gt,
      &custom_gaugeIDA,
      &custom_gaugeIDB,
      &custom_gaugeIDC,
      &custom_gaugeTypeLocked,

      NULL
    };

    #ifdef HAVE_MQTT
    WiFiManagerParameter *parm2Array[] = {

      &custom_useMQTT,
      &custom_state,
      &custom_mqttServer,
      &custom_mqttVers,
      &custom_mqttUser,

      &custom_pubMP,

      NULL
    };
    #endif

    // No carMode if no CM SSID
    if(!*settings.cm_ssid) carMode = false;

    // Transition from NVS-saved data to own management:
    if(!settings.ssid[0] && settings.ssid[1] == 'X') {
        
        // Read NVS-stored WiFi data
        wm.getStoredCredentials(settings.ssid, sizeof(settings.ssid), settings.pass, sizeof(settings.pass));

        #ifdef DG_DBG
        Serial.printf("WiFi Transition: ssid '%s' pass '%s'\n", settings.ssid, settings.pass);
        #endif

        write_settings();
    }

    wm.setHostname(settings.hostName);

    wm.showUploadContainer(haveSD, AA_CONTAINER, rspv, haveSoundPack);
    
    wm.setSaveWiFiCallback(saveWiFiCallback);
    wm.setSaveParamsCallback(saveParamsCallback);
    wm.setPreOtaUpdateCallback(preUpdateCallback);
    wm.setPostOtaUpdateCallback(postUpdateCallback);
    if(haveSD) {
        wm.setPackedOTACallbacks(openDataFileCallback, writeDataFileCallback, closeDataFileCallback);
    }
    wm.setIdDfCallback(idCFCallback, idSpCallback);
    wm.setWebServerCallback(setupWebServerCallback);
    wm.setDelayReplacement(wifiDelayReplacement);
    wm.setGPCallback(gpCallback);
    wm.setPreWiFiScanCallback(preWiFiScanCallback);
    wm.setWaitForWifiConnectCallback(waitForConnectCallback);

    wm.setDashCallback(dashBoardCallback, dashBoardCheckCallback);
    wm.setDashBoard(myDB);

    wm.setCustomHeadElement(myHead);
    wm.setTitle(myTitle);

    wm.setCustomMenuHTML(myCustMenu);

    wm.setCCarMode(carMode);
    wm.setCCarModeCallback(setCMCallback);

    temp = atoi(settings.apChnl);
    if(temp < 0) temp = 0;
    else if(temp > 11) temp = 11;
    if(!temp) temp = random(1, 11);
    wm.setWiFiAPChannel(temp);

    temp = atoi(settings.wifiConRetries);
    if(temp < 1) temp = 1;
    else if(temp > 10) temp = 10;
    wm.setConnectRetries(temp);

    wm.setMenu(wifiMenu, TC_MENUSIZE, false);

    // WiFi Settings
    wm.allocParms(WM_PARM_WIFI, (sizeof(wifiParmArray) / sizeof(WiFiManagerParameter *)) - 1);
    temp = 0;
    while(wifiParmArray[temp]) {
        wm.addParameter(WM_PARM_WIFI, wifiParmArray[temp]);
        temp++;
    }

    // Settings
    wm.allocParms(WM_PARM_SETTINGS, (sizeof(parmArray) / sizeof(WiFiManagerParameter *)) - 1);
    temp = 0;
    while(parmArray[temp]) {
        wm.addParameter(WM_PARM_SETTINGS, parmArray[temp]);
        temp++;
    }

    // HA/MQTT
    #ifdef HAVE_MQTT
    wm.allocParms(WM_PARM_SETTINGS2, (sizeof(parm2Array) / sizeof(WiFiManagerParameter *)) - 1);
    temp = 0;
    while(parm2Array[temp]) {
        wm.addParameter(WM_PARM_SETTINGS2, parm2Array[temp]);
        temp++;
    }
    #endif

    // WiFiParameters were initialized before settings were loaded.
    // Update them to current values now.
    updateConfigPortalValues();

    #ifdef HAVE_MQTT
    useMQTT = evalBool(settings.useMQTT);
    #endif

    wifiHaveSTAConf = carMode ? true : (settings.ssid[0] != 0);

    // See if we have a configured WiFi network to connect to.
    // If we detect "TCD-AP" as the SSID, we make sure that we retry
    // at least 2 times so we have a chance to catch the TCD's AP if 
    // both are powered up at the same time.
    // Also, we disable MQTT if connected to the TCD-AP.
    if(wifiHaveSTAConf) {
        // Assuming all props are powered at the very same time,
        // we try to avoid storming the AP and DHCP server by
        // going one prop after the other.
        // DG are third. (174)
        #define PUP 750
        unsigned long m = millis();
        if(m < PUP) delay(PUP - m);
        if(carMode || !strncmp("TCD-AP", settings.ssid, 6)) {
            if(wm.getConnectRetries() < 2) {
                wm.setConnectRetries(2);
            }
            // Delay to give the TCD some time
            delay(500);
            #ifdef HAVE_MQTT
            useMQTT = false;
            #endif
            connectedToTCDAP = true;
        } 
    } else {
        // No point in retry when we have no WiFi config'd
        wm.setConnectRetries(1);
    }

    // No WiFi powersave features for STA mode here
    wifiOffDelay = origWiFiOffDelay = 0;

    // Eval AP-mode powersave delay
    wifiAPOffDelay = (unsigned long)atoi(settings.wifiAPOffDelay);
    if(wifiAPOffDelay > 0 && wifiAPOffDelay < 10) wifiAPOffDelay = 10;
    wifiAPOffDelay *= (60 * 1000);
    
    // Configure static IP
    if(loadIpSettings()) {
        if(checkIPConfig() && !carMode) {
            IPAddress ip = stringToIp(ipsettings.ip);
            IPAddress gw = stringToIp(ipsettings.gateway);
            IPAddress sn = stringToIp(ipsettings.netmask);
            IPAddress dns = stringToIp(ipsettings.dns);
            wm.setSTAStaticIPConfig(!bootAPwithoutStaticIP, ip, gw, sn, dns);
        }
    }

    // Connect, but defer starting the CP
    wifiConnect(true);

    checkForUpdate();

#ifdef HAVE_MQTT
    if((!settings.mqttServer[0]) || // No server -> no MQTT
       (wifiInAPMode))              // WiFi in AP mode -> no MQTT
        useMQTT = false;  
    
    if(useMQTT) {

        uint16_t mqttPort = 1883;
        char *t;
        int tt;

        if((t = strchr(settings.mqttServer, ':'))) {
            size_t ts = (t - settings.mqttServer) + 1;
            mqttServer = (char *)malloc(ts);
            memset(mqttServer, 0, ts);
            strncpy(mqttServer, settings.mqttServer, t - settings.mqttServer);
            tt = atoi(t + 1);
            if(tt > 0 && tt <= 65535) {
                mqttPort = tt;
            }
        } else {
            mqttServer = settings.mqttServer;
        }

        if(isIp(mqttServer)) {
            mqttClient.setServer(stringToIp(mqttServer), mqttPort);
        } else {
            IPAddress remote_addr;
            if(WiFi.hostByName(mqttServer, remote_addr)) {
                mqttClient.setServer(remote_addr, mqttPort);
            } else {
                /*
                mqttClient.setServer(mqttServer, mqttPort);
                // Disable PING if we can't resolve domain
                mqttDoPing = false;
                */
                useMQTT = false;
                mqttReconnFails = 1; // Abuse for "resolv error"
                Serial.printf("MQTT: Failed to resolve '%s'\n", mqttServer);
            }
        }

        #ifdef DG_DBG
        Serial.printf("MQTT: server '%s' port %d\n", mqttServer, mqttPort);
        #endif
    }

    if(useMQTT) {

        char *t;

        pubMP = evalBool(settings.pubMP);

        // No WiFi power save if we're using MQTT
        origWiFiOffDelay = wifiOffDelay = 0;

        mqttClient.setBufferSize(MQTT_MAX_PACKET_SIZE);
        mqttClient.setVersion(atoi(settings.mqttVers) > 0 ? 5 : 3);
        mqttClient.setClientID(settings.hostName);

        mqttClient.setCallback(mqttCallback);
        mqttClient.setLooper(mqttLooper);

        if(settings.mqttUser[0] != 0) {
            if((t = strchr(settings.mqttUser, ':'))) {
                size_t ts = strlen(settings.mqttUser) + 1;
                mqttUser = (char *)malloc(ts);
                strcpy(mqttUser, settings.mqttUser);
                mqttUser[t - settings.mqttUser] = 0;
                mqttPass = mqttUser + (t - settings.mqttUser + 1);
            } else {
                mqttUser = settings.mqttUser;
            }
        }

        #ifdef DG_DBG
        Serial.printf("MQTT: user '%s' pass '%s'\n", mqttUser, mqttPass);
        #endif
            
        mqttReconnect(true);
        // Rest done in loop
            
    } else {

        #ifdef DG_DBG
        Serial.println("MQTT: Disabled");
        #endif

    }
#endif

    if(WiFi.status() == WL_CONNECTED) {

        // Start the Web Portal
        wifiStartCP();

        // Marry us to the current TCD in carMode
        if(carMode && !*settings.cm_bssid) {
            uint8_t *tcdbssid = WiFi.BSSID();
            if(tcdbssid) {
                #ifdef DG_DBG
                Serial.printf("Now married to TCD with BSSID %02x:%02x:%02x:%02x:%02x:%02x\n", 
                    tcdbssid[0], tcdbssid[1], tcdbssid[2], tcdbssid[3], tcdbssid[4], tcdbssid[5]);
                #endif
                sprintf(settings.cm_bssid, "%02x:%02x:%02x:%02x:%02x:%02x",
                    tcdbssid[0], tcdbssid[1], tcdbssid[2], tcdbssid[3], tcdbssid[4], tcdbssid[5]);
                write_settings();
            }
        }
    }

    wifiSetupDone = true;
}

static void setBool(char c, bool& b)
{
    if(c == '1') {
        b = true;
    } else if(c == '0') {
        b = false;
    }
} 

/*
 * wifi_loop()
 *
 */
void wifi_loop()
{
    char oldCfgOnSD = 0;

#ifdef HAVE_MQTT
    if(useMQTT) {
        if(mqttClient.state() != MQTT_CONNECTING) {
            if(!mqttClient.connected()) {
                if(mqttOldState || mqttRestartPing) {
                    // Disconnection first detected:
                    mqttPingDone = mqttDoPing ? false : true;
                    mqttPingNow = mqttRestartPing ? millisNonZero() : 0;
                    mqttOldState = false;
                    mqttRestartPing = false;
                    mqttSubAttempted = false;
                }
                if(mqttDoPing && !mqttPingDone) {
                    audio_loop();
                    mqttPing();
                    audio_loop();
                }
                if(mqttPingDone) {
                    audio_loop();
                    mqttReconnect();
                    audio_loop();
                }
            } else {
                // Only call Subscribe() if connected
                mqttSubscribe();
                mqttOldState = true;
            }
        }
        mqttClient.loop();
    }
#endif

    if(millis() - lastUpdateCheck > 24*60*60*1000) {
        if(!(csf & CSF_TT) && !dgBusy) {
            if(checkAudioDone()) {
                checkForUpdate();
            }
        }
    }

    if(wifiLoopSaveAction & WLA_SET_CM) {
        bool ocm = carMode;
        carMode = !!(wifiLoopSaveAction & WLA_SET_CM_ON);
        if(!*settings.cm_ssid) carMode = false;
        if(carMode != ocm) {
            dgBusy = 1;  // Force MP "off" state
            mp_stop(true);
            stopAudio();
            saveCarMode();
            if(!(wifiLoopSaveAction & WLA_SET)) {
                prepareReboot();
                delay(1000);
                esp_restart();
            }
        }
        wifiLoopSaveAction &= ~(WLA_SET_CM|WLA_SET_CM_ON);
    }
    
    if(wifiLoopSaveAction & WLA_SET) {

        int temp;

        dgBusy = 1;  // Force MP "off" state
        mp_stop(true);
        stopAudio();

        // Save settings and restart esp32

        #ifdef DG_DBG
        Serial.println("Web Portal: Saving config");
        #endif

        if(wifiLoopSaveAction & WLA_WIFI) {

            // Parameters on WiFi Config page
            // - Checkboxes are written to settings.X by WM (unless WFM_CHK_NO_SAVE)
            // - Parameters that need to be grabbed from the server directly
            //   through getServerParam() must be handled in saveParamsCallback().

            if(wifiLoopSaveAction & WLA_IP) {
                #ifdef DG_DBG
                Serial.println("WiFi: Saving IP config");
                #endif
                writeIpSettings();
            } else if(wifiLoopSaveAction & WLA_DEL_IP) {
                #ifdef DG_DBG
                Serial.println("WiFi: Deleting IP config");
                #endif
                deleteIpSettings();
            }

            // ssid, pass copied to settings in saveWiFiCallback()

            strcpytrim(settings.cm_ssid, custom_ssidcm.getValue(), true);
            strcpytrim(settings.cm_pass, custom_passcm.getValue(), true);
            strcpytrimMAC(settings.cm_bssid, custom_bssidcm.getValue());

            if(*settings.cm_ssid) {
                carMode = evalBool(settings.ecmKludge);
                saveCarMode();
            }

            strcpytrim(settings.hostName, custom_hostName.getValue(), true);
            if(!*settings.hostName) {
                strcpy(settings.hostName, DEF_HOSTNAME);
            } else {
                char *s = settings.hostName;
                for ( ; *s; ++s) *s = tolower(*s);
            }
            mystrcpy(settings.wifiConRetries, &custom_wifiConRetries);
            
            strcpytrim(settings.systemID, custom_sysID.getValue(), true);
            strcpytrim(settings.appw, custom_appw.getValue(), true);
            if((temp = strlen(settings.appw)) > 0) {
                if(temp < 8) {
                    settings.appw[0] = 0;
                }
            }
            mystrcpyWiFiDelay(settings.wifiAPOffDelay, &custom_wifiAPOffDelay);

        } else if(wifiLoopSaveAction & WLA_SET1) {

            // Parameters on Settings page
            // - Checkboxes are written to settings.X by WM (unless WFM_CHK_NO_SAVE)
            // - Parameters that need to be grabbed from the server directly
            //   through getServerParam() must be handled in saveParamsCallback().

            // Extract settings saved only as secSettings
            mystrcpy(settings.Vol, &custom_Vol);
            if(*settings.Vol) {
                int newV = atoi(settings.Vol);
                if(newV >= 0 && newV <= VOL_LEVELS - 1) {
                    aud_state.curVolume = newV;
                }
            }
            setBool(settings.upd[0], showUpdAvail);
            saveAllSecCP();

            // Extract settings saved only as terSettings
            if(haveSD) {
                aud_state.mpShuffle = evalBool(settings.shuffle);
                if(*settings.musicFolder) {
                    temp = atoi(settings.musicFolder);
                    if(temp >= 0 && temp <= 9) {
                        musFolderNum = temp;
                    }
                }
                saveAllTerCP();
            }
            
            mystrcpy(settings.autoRefill, &custom_aRef);
            mystrcpy(settings.autoMute, &custom_aMut);
            mystrcpy(settings.ssTimer, &custom_ssDelay);

            mystrcpy(settings.lIdle, &custom_lIdle);
            mystrcpy(settings.cIdle, &custom_cIdle);
            mystrcpy(settings.rIdle, &custom_rIdle);
            mystrcpy(settings.lEmpty, &custom_lEmpty);
            mystrcpy(settings.cEmpty, &custom_cEmpty);
            mystrcpy(settings.rEmpty, &custom_rEmpty);

            mystrcpy(settings.lThreshold, &custom_lTh);
            mystrcpy(settings.cThreshold, &custom_cTh);
            mystrcpy(settings.rThreshold, &custom_rTh);

            strcpytrim(settings.tcdIP, custom_tcdIP.getValue());
            if(*settings.tcdIP) {
                char *s = settings.tcdIP;
                for ( ; *s; ++s) *s = tolower(*s);
            }
            mystrcpy(settings.SEAdelay, &custom_SEAD);

            oldCfgOnSD = settings.CfgOnSD[0];
            evalCB(settings.CfgOnSD, &custom_CfgOnSD);

            #ifdef HAVE_DOORSWITCH
            mystrcpy(settings.dsDelay, &custom_dsDelay);
            mystrcpy(settings.dsDelayC, &custom_dsDelayC);
            #endif

            // Copy secondary settings to other medium if
            // user changed respective option
            if(oldCfgOnSD != settings.CfgOnSD[0]) {
                moveSettings();
            }

        } else if(wifiLoopSaveAction & WLA_SET2) {

            // Parameters on HA/MQTT Settings page
            // - Checkboxes are written to settings.X by WM (unless WFM_CHK_NO_SAVE)
            // - Parameters that need to be grabbed from the server directly
            //   through getServerParam() must be handled in saveParamsCallback().

            #ifdef HAVE_MQTT
            strcpytrim(settings.mqttServer, custom_mqttServer.getValue());
            strcpyutf8(settings.mqttUser, custom_mqttUser.getValue(), sizeof(settings.mqttUser));
            #endif
            
        }

        write_settings();

        #ifdef DG_DBG
        Serial.println("Web Portal: Restarting ESP....");
        #endif
        Serial.flush();

        prepareReboot();
        delay(1000);
        esp_restart();
    }

    wm.process();

    // WiFi power management
    // If a delay > 0 is configured, WiFi is powered-down after timer has
    // run out. The timer starts when the device is powered-up/boots.
    // There are separate delays for AP mode and STA mode.
    // WiFi can be re-enabled for the configured time by holding '7'
    // on the keypad.
    // NTP requests will re-enable WiFi (in STA mode) for a short
    // while automatically.
    if(wifiInAPMode) {
        // Disable WiFi in AP mode after a configurable delay (if > 0)
        if(wifiAPOffDelay > 0) {
            if(!wifiAPIsOff && (millis() - wifiAPModeNow >= wifiAPOffDelay)) {
                if(!WiFi.softAPgetStationNum()) {
                    wifiOff(false);
                    wifiAPIsOff = true;
                    wifiIsOff = false;
                    #ifdef DG_DBG
                    Serial.println("WiFi (AP-mode) switched off (power-save)");
                    #endif
                } else {
                    wifiAPModeNow += (wifiAPOffDelay / 10);   // Check again later
                }
            }
        }
    } else {
        // Disable WiFi in STA mode after a configurable delay (if > 0)
        if(origWiFiOffDelay > 0) {
            if(!wifiIsOff && (millis() - wifiOnNow >= wifiOffDelay)) {
                wifiOff(false);
                wifiIsOff = true;
                wifiAPIsOff = false;
                #ifdef DG_DBG
                Serial.println("WiFi (STA-mode) switched off (power-save)");
                #endif
            }
        }
    }

}

static void wifiConnect(bool deferConfigPortal)
{
    char realAPName[16];
    char *mssid, *mpass, *mbssid;
    char *appw = bootAPwithoutPW ? NULL : settings.appw;
    
    if(carMode) {
        mssid = settings.cm_ssid;
        mpass = settings.cm_pass;
        mbssid = settings.cm_bssid;
    } else {
        mssid = settings.ssid;
        mpass = settings.pass;
        mbssid = settings.bssid;
    }

    strcpy(realAPName, apName);
    if(settings.systemID[0]) {
        strcat(realAPName, settings.systemID);
    }
    
    // Connect using saved credentials if they exist
    // If connection fails it starts an access point with the specified name
    if(wm.wifiConnect(mssid, mpass, mbssid, realAPName, appw)) {
        #ifdef DG_DBG
        Serial.println("WiFi connected");
        #endif

        // During boot, we start the CP later
        if(!deferConfigPortal) {
            wm.startWebPortal();
        }

        // Allow modem sleep:
        // WIFI_PS_MIN_MODEM is the default, and activated when calling this
        // with "true". When this is enabled, received WiFi data can be
        // delayed for as long as the DTIM period.
        // Disable modem sleep, don't want delays accessing the CP or
        // with MQTT.
        WiFi.setSleep(false);

        // Set transmit power to max; we might be connecting as STA after
        // a previous period in AP mode.
        #ifdef DG_DBG
        {
            wifi_power_t power = WiFi.getTxPower();
            Serial.printf("WiFi: Max TX power in STA mode %d\n", power);
        }
        #endif
        WiFi.setTxPower(WIFI_POWER_19_5dBm);

        wifiInAPMode = false;
        wifiIsOff = false;
        wifiOnNow = millis();
        wifiAPIsOff = false;  // Sic! Allows checks like if(wifiAPIsOff || wifiIsOff)

        // Now delete static IP if user likely wanted us to.
        // (Same boot-procedure also clears AP pw, which
        // does not apply in STA mode. So we're guessing
        // if connected, user likely wanted us to delete
        // the static IP.)
        if(!carMode && bootAPwithoutStaticIP) {
            deleteIpSettings();
            bootAPwithoutStaticIP = false;
        }

    } else {

        #ifdef DG_DBG
        Serial.println("Config portal running in AP-mode");
        #endif

        {
            #ifdef DG_DBG
            int8_t power;
            esp_wifi_get_max_tx_power(&power);
            Serial.printf("WiFi: Max TX power %d\n", power);
            #endif

            // Try to avoid "burning" the ESP when the WiFi mode
            // is "AP" by reducing the max. transmit power.
            // The choices are:
            // WIFI_POWER_19_5dBm    = 19.5dBm
            // WIFI_POWER_19dBm      = 19dBm
            // WIFI_POWER_18_5dBm    = 18.5dBm
            // WIFI_POWER_17dBm      = 17dBm
            // WIFI_POWER_15dBm      = 15dBm
            // WIFI_POWER_13dBm      = 13dBm
            // WIFI_POWER_11dBm      = 11dBm
            // WIFI_POWER_8_5dBm     = 8.5dBm
            // WIFI_POWER_7dBm       = 7dBm     <-- proven to avoid any issues
            // WIFI_POWER_5dBm       = 5dBm
            // WIFI_POWER_2dBm       = 2dBm
            // WIFI_POWER_MINUS_1dBm = -1dBm
            WiFi.setTxPower(WIFI_POWER_7dBm);

            #ifdef DG_DBG
            esp_wifi_get_max_tx_power(&power);
            Serial.printf("WiFi: Max TX power set to %d\n", power);
            #endif
        }

        wifiInAPMode = true;
        wifiAPIsOff = false;
        wifiAPModeNow = millis();
        wifiIsOff = false;    // Sic!

    }
}

static void wifiOff(bool force)
{
    if(!force) {
        if( (!wifiInAPMode && wifiIsOff) ||
            (wifiInAPMode && wifiAPIsOff) ) {
            return;
        }
    }

    // Parm for disableWiFi() is "waitForOFF"
    // which should be true if we stop in AP
    // mode and immediately re-connect, without
    // process()ing for a while after this call.
    // "force" is true if we want to try to
    // reconnect after disableWiFi(), false if 
    // we disconnect upon timer expiration, 
    // so it matches the purpose.
    // "false" also does not cause any delays,
    // while "true" may take up to 2 seconds.
    wm.disableWiFi(force);
}

void wifiOn(unsigned long newDelay, bool alsoInAPMode, bool deferCP)
{
    unsigned long desiredDelay;
    unsigned long Now = millis();
    
    // wifiON() is called when the user pressed button 1 (with alsoInAPMode
    // TRUE)
    //
    // Pressing button 1 serves two purposes: To re-enable WiFi if in power
    // save mode, and to re-connect to a configured WiFi network if we failed
    // to connect to that network at the last connection attempt. In both cases,
    // the Web Portal is started.
    //    
    // "wifiInAPMode" only tells us our latest mode; if the configured WiFi
    // network was - for whatever reason - was not available when we
    // tried to (re)connect, "wifiInAPMode" is true.

    // At this point, wifiInAPMode reflects the state after
    // the last connection attempt.

    if(alsoInAPMode) {    // User pressed button 1
        
        if(wifiInAPMode) {  // We are in AP mode

            if(!wifiAPIsOff) {

                // If ON but no user-config'd WiFi network -> bail
                if(!wifiHaveSTAConf) {
                    // Best we can do is to restart the timer
                    wifiAPModeNow = Now;
                    return;
                }

                // If ON and User has config's a NW, disable WiFi at this point
                // (in hope of successful connection below)
                wifiOff(true);

            }

        } else {            // We are in STA mode

            // If WiFi is not off, check if caller wanted
            // to start the CP, and do so, if not running
            if(!wifiIsOff && (WiFi.status() == WL_CONNECTED)) {
                if(!deferCP) {
                    if(!wm.getWebPortalActive()) {
                        wm.startWebPortal();
                    }
                }
                // Restart timer
                wifiOnNow = Now;
                return;
            }

        }

    } else
        return;

    // (Re)connect
    wifiConnect(deferCP);

    // Restart timers
    // Note that wifiInAPMode now reflects the
    // result of our above wifiConnect() call

    Now = millis();

    if(wifiInAPMode) {

        #ifdef DG_DBG
        Serial.println("wifiOn: in AP mode after connect");
        #endif
      
        wifiAPModeNow = Now;
        
        #ifdef DG_DBG
        if(wifiAPOffDelay > 0) {
            Serial.printf("Restarting WiFi-off timer (AP mode); delay %d\n", wifiAPOffDelay);
        }
        #endif
        
    } else {

        #ifdef DG_DBG
        Serial.println("wifiOn: in STA mode after connect");
        #endif

        if(origWiFiOffDelay) {
            desiredDelay = (newDelay > 0) ? newDelay : origWiFiOffDelay;
            if((Now - wifiOnNow >= wifiOffDelay) ||                    // If delay has run out, or
               (wifiOffDelay - (Now - wifiOnNow))  < desiredDelay) {   // new delay exceeds remaining delay:
                wifiOffDelay = desiredDelay;                           // Set new timer delay, and
                wifiOnNow = Now;                                       // restart timer
                #ifdef DG_DBG
                Serial.printf("Restarting WiFi-off timer; delay %d\n", wifiOffDelay);
                #endif
            }
        }

        if(!lastUpdateLiveCheck || (millis() - lastUpdateLiveCheck > 6*60*60*1000)) {
            checkForUpdate();
        }

    }
}

// Check if a longer interruption due to a re-connect is to
// be expected when calling wifiOn(true, xxx).
bool wifiOnWillBlock()
{
    if(wifiInAPMode) {  // We are in AP mode
        if(!wifiAPIsOff) {
            if(!wifiHaveSTAConf) {
                return false;
            }
        }
    } else {            // We are in STA mode
        if(!wifiIsOff && (WiFi.status() == WL_CONNECTED)) 
            return false;
    }

    return true;
}

void wifiRestartPSTimer()
{
    if(wifiInAPMode) {
        wifiAPModeNow = millis();
    } else {
        wifiOnNow = millis();
    }
}

void wifiStartCP()
{
    if(wifiInAPMode || wifiIsOff)
        return;

    wm.startWebPortal();
}

static void checkForUpdate()
{
    int cver = 0, crev = 0, uver = 0, urev = 0;
    bool haveCVer = false;

    *newversion = 0;

    lastUpdateCheck = millis();

    if(connectedToTCDAP || sscanf(CURRVERSION, "V%d.%d", &cver, &crev) != 2) {
        lastUpdateLiveCheck = millisNonZero();
        return;
    }
    
    if(WiFi.status() == WL_CONNECTED) {
        IPAddress remote_addr;
        if(WiFi.hostByName(WEBHOME "v.out-a-ti.me", remote_addr)) {
            if(remote_addr[0] + remote_addr[1] == remote_addr[3]) {
                uver = remote_addr[0]; urev = remote_addr[1];
                if(uver) saveUpdVers(uver, urev);
            }
        }
        lastUpdateLiveCheck = millisNonZero();
    } else {
        loadUpdVers(uver, urev);
    }

    if(uver) {
        haveCVer = true;
        if(((uver << 8) | urev) > ((cver << 8) | crev)) {
            snprintf(newversion, sizeof(newversion), "%d.%02d", uver, urev);
        }
    }

    wm.setDownloadLink(r_link, haveCVer, (*newversion) ? newversion : NULL);
}

bool updateAvailable()
{
    return (*newversion != 0);
}

bool checkIPConfig()
{
    return (*ipsettings.ip            &&
            isIp(ipsettings.ip)       &&
            isIp(ipsettings.gateway)  &&
            isIp(ipsettings.netmask)  &&
            isIp(ipsettings.dns));
}

// This is called when the WiFi config is to be saved. 
// SSID, password and BSSID are copied to settings here.
// Static IP and other parameters are taken from WiFiManager's server.
static void saveWiFiCallback(const char *ssid, const char *pass, const char *bssid)
{
    char ipBuf[20] = "";
    char gwBuf[20] = "";
    char snBuf[20] = "";
    char dnsBuf[20] = "";
    bool invalConf = false;

    #ifdef DG_DBG
    Serial.println("saveWiFiCallback");
    #endif

    // clear as strncpy might leave us unterminated
    memset(ipBuf, 0, 20);
    memset(gwBuf, 0, 20);
    memset(snBuf, 0, 20);
    memset(dnsBuf, 0, 20);

    String temp;
    temp.reserve(16);
    if((temp = wm.server->arg(FPSTR(WMS_ip))) != "") {
        strncpy(ipBuf, temp.c_str(), 19);
    } else invalConf |= true;
    if((temp = wm.server->arg(FPSTR(WMS_sn))) != "") {
        strncpy(snBuf, temp.c_str(), 19);
    } else invalConf |= true;
    if((temp = wm.server->arg(FPSTR(WMS_gw))) != "") {
        strncpy(gwBuf, temp.c_str(), 19);
    } else invalConf |= true;
    if((temp = wm.server->arg(FPSTR(WMS_dns))) != "") {
        strncpy(dnsBuf, temp.c_str(), 19);
    } else invalConf |= true;

    #ifdef DG_DBG
    if(strlen(ipBuf) > 0) {
        Serial.printf("IP:%s / SN:%s / GW:%s / DNS:%s\n", ipBuf, snBuf, gwBuf, dnsBuf);
    } else {
        Serial.println("Static IP unset, using DHCP");
    }
    #endif

    if(!invalConf && isIp(ipBuf) && isIp(gwBuf) && isIp(snBuf) && isIp(dnsBuf)) {

        #ifdef DG_DBG
        Serial.println("All IPs valid");
        #endif

        wifiLoopSaveAction |= WLA_IP;
          
        memset((void *)&ipsettings, 0, sizeof(ipsettings));
        strcpy(ipsettings.ip, ipBuf);
        strcpy(ipsettings.gateway, gwBuf);
        strcpy(ipsettings.netmask, snBuf);
        strcpy(ipsettings.dns, dnsBuf);

    } else {

        #ifdef DG_DBG
        if(*ipBuf) {
            Serial.println("Invalid IP");
        }
        #endif

        wifiLoopSaveAction |= WLA_DEL_IP;

    }
    
    // ssid is the (new?) ssid to connect to, pass the password.
    // (We don't need to compare to the old ones, the settings
    // hash will decide on save/not save.)
    // This is also used to "forget" a saved WiFi network, in
    // which case ssid and pass are empty strings.
    clearWiFiCredentials();
    if(*ssid) {
        strncpy(settings.ssid, ssid, sizeof(settings.ssid) - 1);
        strncpy(settings.pass, pass, sizeof(settings.pass) - 1);
        strncpy(settings.bssid, bssid, sizeof(settings.bssid) - 1);
    }

    #ifdef DG_DBG
    Serial.printf("saveWiFiCallback: New ssid '%s'\n", settings.ssid);
    Serial.printf("saveWiFiCallback: New pass '%s'\n", settings.pass);
    Serial.printf("saveWiFiCallback: New bssid '%s'\n", settings.bssid);
    #endif

    // Other parameters on WiFi Config page that
    // need grabbing directly from the server

    getServerParam("apchnl", settings.apChnl, 2, 0, 11, DEF_AP_CHANNEL);
    
    wifiLoopSaveAction |= WLA_WIFI;
}


// This is the callback from the actual Params page. We read out
// the WM "Settings" parameters and save them.
// paramspage is 1 or 2
static void saveParamsCallback(int paramspage)
{
    wifiLoopSaveAction |= (1 << (paramspage - 1 + WLA_SET1_B));

    switch(paramspage) {
    case 1:
        getServerParam("mfol", settings.musicFolder, 1, 0, 9, 0);
        #ifdef HAVE_DOORSWITCH
        getServerParam("dstto", settings.dsTTout, 1, 0, 1, DEF_DS_TTOUT);
        #endif
        if(!gaugeTypeLocked) {
            getServerParam("gatyA", settings.gaugeIDA, 2, 0, gauges.max_id_small, DEF_GAUGE_TYPE);
            getServerParam("gatyB", settings.gaugeIDB, 2, 0, gauges.max_id_small, DEF_GAUGE_TYPE);
            getServerParam("gatyC", settings.gaugeIDC, 2, 0, gauges.max_id_large, DEF_GAUGE_TYPE);
        }
        break;
    case 2:
        #ifdef HAVE_MQTT
        getServerParam("mprot", settings.mqttVers, 1, 0, 1, 0);
        #endif
        break;
    }
}

// This is called before a firmware updated is initiated.
// Disable WiFi-off-timers.
static void preUpdateCallback()
{
    wifiAPOffDelay = 0;
    origWiFiOffDelay = 0;

    dgBusy = 1;  // Force MP "off" state
    mp_stop(true);
    stopAudio();

    flushDelayedSave();

    // Switch gauges and lights off
    gaugesCompleteOff();

    showWaitSequence();
}

// This is called after a firmware updated has finished.
// parm = true of ok, false if error.
static void postUpdateCallback(bool res)
{
    Serial.flush();
    prepareReboot();

    // WM sends a MDNS-good-bye and reboots after 
    // this callback. Since we send the good-bye
    // in prepareReboot(), no point in returning.
    delay(1000);
    esp_restart();
}

static bool preWiFiScanCallback()
{
    // Do not allow a WiFi scan under some circumstances (as
    // it may disrupt sequences)
    
    if(csf & (CSF_TT|CSF_EMPTYALM|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))
        return false;

    return true;
}

static void waitForConnectCallback()
{
    audio_lookup_files();
}

static void wifiDelayReplacement(unsigned int mydel)
{
    if((mydel > 30) && audioInitDone) {
        unsigned long startNow = millis();
        while(millis() - startNow < mydel) {
            audio_loop();
            delay(20);
        }
    } else {
        delay(mydel);
    }
}

void gpCallback(int reason)
{
    // Called when WM does stuff that might
    // take some time, like before and after
    // HTTPSend().
    // MUST NOT call wifi_loop() !!!
    
    if(audioInitDone) {
        switch(reason) {
        case WM_LP_PREHTTPSEND:
        case WM_LP_NONE:
        case WM_LP_POSTHTTPSEND:
            audio_loop();
            yield();
            break;
        }
    }
}

static void setCMCallback(bool enable)
{
    wifiLoopSaveAction |= WLA_SET_CM;
    if(enable) wifiLoopSaveAction |= WLA_SET_CM_ON;
    else       wifiLoopSaveAction &= ~WLA_SET_CM_ON;
}

static bool dashBoardCallback(unsigned int cmd)
{
    byte i[2];
    
    i[0] = cmd & 0xff;
    i[1] = (cmd >> 8) & 0xff;

    // Keep WiFi from entering power-save while
    // user is actively using the Dash Board
    wifiRestartPSTimer();
    
    return mqttCallback(NULL, i, 5);
}

static int dashBoardCheckCallback(const struct dashBoard *dbe)
{
    int res = 0;
    int c = dbe->cmd & 0x7f;
    int p = dbe->cmd >> 8;
    switch(c) {
    case 9:
        p &= 0x7f;
        if(p > 9 || (mfstatus[p] != 1 && mfstatus[p] != -1)) {
            res |= WM_DB_RFLG_DIS;
        }
        break;
    #ifdef HAVE_DOORSWITCH
    case 10:
    case 11:
        // Commands ignored if "use door switches" enabled in CP
        // (would interfere with switch logic otherwise)
        if(dsPlay) res |= WM_DB_RFLG_DIS;
        break;
    #endif
    case 12:
        p &= 0x7f;
        if(p < 1 || p > 9 || !have_key_sound(p)) {
            res |= WM_DB_RFLG_DIS;
        }
        break;
    }
    return res;
}

// Use this only ahead of reboots.
void wifiMDNSGoodBye()
{
    #ifdef WM_MDNS
    wm.sendMDNSgoodBye();
    #endif
}

static void setBoolAndUpdCB(bool myBool, char *sett, WiFiManagerParameter *wmParm)
{
    sett[0] = myBool ? '1' : '0';
    sett[1] = 0;
    setCBVal(wmParm, sett);
}

static void updateConfigPortalValues()
{
    // Make sure the settings form has the correct values
    wm.updateParameters(WM_PARM_WIFI);
    wm.updateParameters(WM_PARM_SETTINGS);
    #ifdef HAVE_MQTT
    wm.updateParameters(WM_PARM_SETTINGS2);
    #endif

    updateConfigPortalVolValues();
}

void updateConfigPortalVolValues()
{
    if(aud_state.curVolume > VOL_LEVELS - 1) aud_state.curVolume = DEFAULT_VOLUME;
    sprintf(settings.Vol, "%d", aud_state.curVolume);    
    custom_Vol.setValue(settings.Vol);
}

void updateConfigPortalShufValues()
{
    setBoolAndUpdCB(aud_state.mpShuffle, settings.shuffle, &custom_shuffle);
}

void updateConfigPortalUpdValues()
{
    setBoolAndUpdCB(showUpdAvail, settings.upd, &custom_upd);
}

static const char *buildBanner(const char *msg, const char *col, int op) 
{   // "%s%s%s%s</div>";
    unsigned int l = STRLEN(bannerStart) + 7 + STRLEN(bannerMid) + strlen(msg) + 6 + 4;

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }
    
    char *str = (char *)malloc(l);
    sprintf(str, bannerGen, bannerStart, col, bannerMid, msg);        

    return str;
}

static unsigned int calcSelectMenu(const char * const *theHTML, int cnt, char *setting, bool indent = false)
{
    int sr = atoi(setting);

    unsigned int l = 0;

    l += STRLEN(custHTMLHdr1);
    if(indent) l += STRLEN(custHTMLHdrI);
    l += STRLEN(custHTMLHdr2);
    l += strlen(theHTML[0]);
    l += STRLEN(custHTMLSHdr);
    l += strlen(setting);
    l += (STRLEN(custHTMLSelFmt) - (2*2));
    l += (3*strlen(theHTML[1]));
    for(int i = 0; i < cnt - 2; i++) {
        if(sr == i) l += STRLEN(custHTMLSel);
        l += (strlen(theHTML[i+2]) - 2);
        l += strlen((i == cnt - 3) ? osde : ooe);
    }

    return l + 8;
}

static void buildSelectMenu(char *target, const char * const *theHTML, int cnt, char *setting, bool indent = false)
{
    int sr = atoi(setting);

    strcpy(target, custHTMLHdr1);
    if(indent) strcat(target, custHTMLHdrI);
    strcat(target, custHTMLHdr2);
    strcat(target, theHTML[1]);
    strcat(target, theHTML[0]);
    strcat(target, custHTMLSHdr);
    strcat(target, setting);
    sprintf(target + strlen(target), custHTMLSelFmt, theHTML[1], theHTML[1]);
    for(int i = 0; i < cnt - 2; i++) {
        if(sr == i) strcat(target, custHTMLSel);
        sprintf(target + strlen(target), 
            theHTML[i+2], (i == cnt - 3) ? osde : ooe);
    }
}

static const char *wmBuildSelect(const char *dest, int op, const char * const *src, int count, char *setting, bool indent = false)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    unsigned int l = calcSelectMenu(src, count, setting, indent);

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }
    
    char *str = (char *)malloc(l);

    buildSelectMenu(str, src, count, setting, indent);
    
    return str;
}

static unsigned int lengthRadioButtons(const char * const *theHTML, int cnt, char *setting)
{
    unsigned int mysize = STRLEN(rad0) - 2 + strlen(theHTML[0]) + strlen(theHTML[1]);
    int i, j = strlen(theHTML[2]), sr = atoi(setting);
    
    for(i = 0; i < cnt; i++) {
        mysize += STRLEN(rad1) - (8*2) + (3*j) + (3*2) + ((i==sr) ? STRLEN(radchk) : 0) + strlen(theHTML[3+i]);
    }
    mysize += STRLEN(rad99);
    mysize += 8;  // safety

    return mysize;
}

static void buildRadioButtons(char *target, const char * const *theHTML, int cnt, char *setting)
{
    int i, sr = atoi(setting);
    
    sprintf(target, rad0, theHTML[0]);
    strcat(target, theHTML[1]);
    
    for(i = 0; i < cnt; i++) {
        sprintf(target+strlen(target), rad1, theHTML[2], i, theHTML[2], i, (i==sr) ? radchk : "", theHTML[2], i, theHTML[3+i]);
    }
    strcat(target, rad99);
}

static const char *wmBuildRadioButtons(const char *dest, int op, const char * const *theHTML, int cnt, char *setting)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    unsigned int l = lengthRadioButtons(theHTML, cnt, setting);

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }
    
    char *str = (char *)malloc(l);

    buildRadioButtons(str, theHTML, cnt, setting);
    
    return str;
}

static const char *wmBuildTCDAPList(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    unsigned int l = STRLEN(tcdList) + 4 + (bttfnHaveTCDSSID ? strlen(TCDSSID) : 0);

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }

    char *str = (char *)malloc(l);

    sprintf(str, tcdList, bttfnHaveTCDSSID ? TCDSSID : "");

    return str;
}

static const char *wmBuildTCDSSID(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    if(!bttfnHaveTCDSSID)
        return NULL;

    unsigned int l = STRLEN(tcdSSIDp) + STRLEN(tcdSSID0) + 4;
    l += strlen(TCDSSID);

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }

    char *str = (char *)malloc(l);

    sprintf(str, tcdSSIDp, tcdSSID0, TCDSSID);

    return str;
}

static const char *wmBuildTCDPW(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    if(!bttfnHaveTCDSSID)
        return NULL;

    unsigned int l = STRLEN(tcdSSIDq) + STRLEN(tcdSSID0) + (TCDpwMarker ? STRLEN(tcdAPPW2) : STRLEN(tcdAPPW1)) + 4;

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }

    char *str = (char *)malloc(l);

    sprintf(str, tcdSSIDq, tcdSSID0, TCDpwMarker ? tcdAPPW2 : tcdAPPW1);

    return str;
}

static const char *wmBuildApChnl(const char *dest, int op)
{
    return wmBuildSelect(dest, op, apChannelCustHTMLSrc, 14, settings.apChnl, false);
}

static const char *wmBuildBestApChnl(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    int32_t mychan = 0;
    int qual = 0;

    if(wm.getBestAPChannel(mychan, qual)) {
        unsigned int l = STRLEN(bestAP) - (5*2) + STRLEN(bannerStart) + 6 + STRLEN(bannerMid) + 4 + STRLEN(badWiFi) + 1 + 8;
        if(op == WM_CP_LEN) {
            wmLenBuf = l;
            return (const char *)&wmLenBuf;
        }
        char *str = (char *)malloc(l);
        sprintf(str, bestAP, bannerStart, qual < 0 ? col_r : (qual > 0 ? col_g : col_gr), bannerMid, mychan, qual < 0 ? badWiFi : "");
        return str;
    }

    return NULL;
}

static const char *wmBuildMusicFolder(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    *settings.musicFolder = musFolderNum + '0';
    settings.musicFolder[1] = 0;

    unsigned int l = calcSelectMenu(musFoldCustHTMLSrc, 12, settings.musicFolder);

    for(int i = 0; i < 10; i++) {
        l -= 2; // "%s"
        l += strlen(musFoldStates[mfstatus[i] + 4]);
    }

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }

    char *target = (char *)malloc(l);

    strcpy(target, custHTMLHdr1);
    strcat(target, custHTMLHdr2);
    strcat(target, musFoldCustHTMLSrc[1]);
    strcat(target, musFoldCustHTMLSrc[0]);
    strcat(target, custHTMLSHdr);
    strcat(target, settings.musicFolder);
    sprintf(target + strlen(target), custHTMLSelFmt, musFoldCustHTMLSrc[1], musFoldCustHTMLSrc[1]);
    for(int i = 0; i < 12 - 2; i++) {
        if(musFolderNum == i) strcat(target, custHTMLSel);
        sprintf(target + strlen(target), 
            musFoldCustHTMLSrc[i+2], musFoldStates[mfstatus[i] + 4], (i == 12 - 3) ? osde : ooe);
    }

    return target;
}

static unsigned int calcGaugeType(const char *label, char *setting, const char *nameExt, bool isSmall)
{
    int tt = atoi(setting);
    int num = isSmall ? gauges.num_types_small : gauges.num_types_large;
    const struct ga_types *gat;
    unsigned int l;
    
    l =  STRLEN(custHTMLHdr1) + STRLEN(custHTMLHdr2) + STRLEN(gaTyCustHTML1);
    l += strlen(nameExt);
    l += STRLEN(gaTyCustHTML1a);
    l += strlen(label);
    l += STRLEN(gaTyCustHTML1b);
    l += strlen(setting);
    l += STRLEN(gaTyCustHTML2);
    l += strlen(nameExt);
    l += STRLEN(gaTyCustHTML2a);
    l += strlen(nameExt);
    l += STRLEN(gaTyCustHTML2b);
    if(gaugeTypeLocked) l += 10;    // "disabled"
    l += STRLEN(gaTyCustHTML3);
    for (int i = 0; i < num; i++) {
        gat = gauges.getGTStruct(isSmall, i);
        l += STRLEN(gaTyOptP1);
        l += 8;
        if(tt == gat->id) l += STRLEN(custHTMLSel);
        l++;
        l += strlen(gat->name);
        l += STRLEN(gaTyOptP3);
    }
    l += STRLEN(gaTyCustHTMLE);

    return l + 8;
}

static void makeGaugeType(char *target, const char *label, char *setting, const char *nameExt, bool isSmall)
{
    int tt = atoi(setting);
    int num = isSmall ? gauges.num_types_small : gauges.num_types_large;
    const struct ga_types *gat;
    char gaTyBuf[8];
    
    strcpy(target, custHTMLHdr1);
    strcat(target, custHTMLHdr2);
    strcat(target, gaTyCustHTML1);
    strcat(target, nameExt);
    strcat(target, gaTyCustHTML1a);
    strcat(target, label);
    strcat(target, gaTyCustHTML1b);
    strcat(target, setting);
    strcat(target, gaTyCustHTML2);
    strcat(target, nameExt);
    strcat(target, gaTyCustHTML2a);
    strcat(target, nameExt);
    strcat(target, gaTyCustHTML2b);
    if(gaugeTypeLocked) {
        strcat(target, " disabled");
    } 
    strcat(target, gaTyCustHTML3);
    for (int i = 0; i < num; i++) {
        gat = gauges.getGTStruct(isSmall, i);
        strcat(target, gaTyOptP1);
        sprintf(gaTyBuf, "%d'", gat->id);
        strcat(target, gaTyBuf);
        if(tt == gat->id) strcat(target, custHTMLSel);
        strcat(target, ">");
        strcat(target, gat->name);
        strcat(target, gaTyOptP3);
    }
    strcat(target, gaTyCustHTMLE);
}

static const char *buildGauge(const char *label, char *setting, const char *nameExt, bool isSmal, int op)
{
    unsigned int l = calcGaugeType(label, setting, nameExt, isSmal);

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }

    char *str = (char *)malloc(l);
    
    makeGaugeType(str, label, setting, nameExt, isSmal);

    return str;
}

static const char *wmBuildgaugeA(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    return buildGauge("'Primary'", settings.gaugeIDA, "A", true, op);
}

static const char *wmBuildgaugeB(const char *dest, int op) 
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }
   
    return buildGauge("'Percent'", settings.gaugeIDB, "B", true, op);
}

static const char *wmBuildgaugeC(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    return buildGauge("'Roentgens'", settings.gaugeIDC, "C", false, op);
}

static const char *wmBuildgaugeLocked(const char *dest, int op)
{
    if(op != WM_CP_DESTROY) {
        if(gaugeTypeLocked) {
            if(op == WM_CP_LEN) {
                wmLenBuf = STRLEN(gaTyLockedHintHTML);
                return (const char *)&wmLenBuf;
            }
            return gaTyLockedHintHTML;
        } 
    }
    
    return NULL;
}

static const char *wmBuildHaveSD(const char *dest, int op)
{
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }
    
    if(haveSD)
        return NULL;

    return buildBanner(haveNoSD, col_r, op);
}

static const char *wmBuildDsTTOUT(const char *dest, int op)
{
    return wmBuildRadioButtons(dest, op, dsttoutCustHTMLSrc, 2, settings.dsTTout);
}

#ifdef HAVE_MQTT
static const char *wmBuildMQTTprot(const char *dest, int op)
{
    return wmBuildSelect(dest, op, mqttpCustHTMLSrc, 4, settings.mqttVers, false);
}

static const char *wmBuildMQTTstate(const char *dest, int op)
{
    // Check original setting, not "useMQTT" which
    // might be overruled.
    if(!evalBool(settings.useMQTT)) {
        return NULL;
    }
    
    if(op == WM_CP_DESTROY) {
        if(dest) free((void *)dest);
        return NULL;
    }

    int s = 0;
    const char *msg = NULL;
    const char *cls = col_r;

    if(!useMQTT) {
        if(mqttReconnFails) {
            msg = mqttMsgResolvErr;
        } else {
            msg = mqttMsgDisabled;
            cls = col_gr;
        }
    } else {
        s = mqttClient.state();
        switch(s) {
        case MQTT_CONNECTED:
            msg = mqttMsgConnected;
            cls = col_g;
            break;
        case MQTT_CONNECTING:
            msg = mqttMsgConnecting;
            cls = col_gr;
            break;
        case MQTT_CONNECTION_TIMEOUT:
            msg = mqttMsgTimeout;
            break;
        case MQTT_CONNECTION_LOST:
        case MQTT_CONNECT_FAILED:
            msg = mqttMsgFailed;
            break;
        case MQTT_DISCONNECTED:
            msg = mqttMsgDisconnected;
            break;
        case MQTT_CONNECT_BAD_PROTOCOL:
        case MQTT_CONNECT_BAD_CLIENT_ID:
        case 129:
        case 130:
        case 132:
        case 133:
            msg = mqttMsgBadProtocol;
            break;
        case MQTT_CONNECT_UNAVAILABLE:
        case 136:
        case 137:
            msg = mqttMsgUnavailable;
            break;
        case MQTT_CONNECT_BAD_CREDENTIALS:
        case MQTT_CONNECT_UNAUTHORIZED:
        case 134:
        case 135:
        case 138:
        case 140:
        case 156:
        case 157:
            msg = mqttMsgBadCred;
            break;
        default:
            msg = mqttMsgGenError;
            break;
        }
    }

    // "%s%s%s%s%s (%d)</div>"
    unsigned int l = STRLEN(mqttStatus) - (6*2) + STRLEN(bannerStart) + strlen(cls) + 20 + STRLEN(bannerMid) + strlen(msg) + 6;

    if(op == WM_CP_LEN) {
        wmLenBuf = l;
        return (const char *)&wmLenBuf;
    }

    char *str = (char *)malloc(l);

    sprintf(str, mqttStatus, bannerStart, cls, ";margin-bottom:10px", bannerMid, msg, s);

    return str;
}
#endif


/*
 * Audio data uploader
 */
static void doReboot()
{
    delay(1000);
    prepareReboot();
    delay(1000);
    esp_restart();
}

static void allocUplArrays()
{
    if(opType) free((void *)opType);
    opType = (int *)malloc(MAX_SIM_UPLOADS * sizeof(int));
    if(ACULerr) free((void *)ACULerr);
    ACULerr = (int *)malloc(MAX_SIM_UPLOADS * sizeof(int));;
    memset(opType, 0, MAX_SIM_UPLOADS * sizeof(int));
    memset(ACULerr, 0, MAX_SIM_UPLOADS * sizeof(int));
}

static void setupWebServerCallback()
{
    wm.server->on(R_updateacdone, HTTP_POST, &handleUploadDone, &handleUploading);
}

static void doCloseACFile(int idx, bool doRemove)
{
    if(haveACFile) {
        closeACFile(acFile);
        haveACFile = false;
    }
    if(doRemove) removeACFile(idx);  
}

static void handleUploading()
{
    HTTPUpload& upload = wm.server->upload();

    if(upload.status == UPLOAD_FILE_START) {

          String c = upload.filename;
          static const char *illChrs = "|~><:*?\" ";
          int temp;
          char tempc;

          if(numUploads >= MAX_SIM_UPLOADS) {
            
              haveACFile = false;

          } else {

              c.toLowerCase();
    
              // Remove path and some illegal characters
              tempc = '/';
              for(int i = 0; i < 2; i++) {
                  if((temp = c.lastIndexOf(tempc)) >= 0) {
                      if(c.length() - 1 > temp) {
                          c = c.substring(temp);
                      } else {
                          c = "";
                      }
                      break;
                  }
                  tempc = '\\';
              }
              for(int i = 0; i < strlen(illChrs); i++) {
                  c.replace(illChrs[i], '_');
              }
              if(!c.indexOf("..")) {
                  c.replace("..", "");
              }
    
              if(!numUploads) {
                  allocUplArrays();
                  preUpdateCallback();
              }
    
              haveACFile = openUploadFile(c, acFile, numUploads, haveAC, opType[numUploads], ACULerr[numUploads]);

              if(haveACFile && opType[numUploads] == 1) {
                  haveAC = true;
              }

          }

    } else if(upload.status == UPLOAD_FILE_WRITE) {

          if(haveACFile) {
              if(writeACFile(acFile, upload.buf, upload.currentSize) != upload.currentSize) {
                  doCloseACFile(numUploads, true);
                  ACULerr[numUploads] = UPL_WRERR;
              }
          }

    } else if(upload.status == UPLOAD_FILE_END) {

        if(numUploads < MAX_SIM_UPLOADS) {

            doCloseACFile(numUploads, false);
    
            if(opType[numUploads] >= 0) {
                renameUploadFile(numUploads);
            }
    
            numUploads++;

        }
      
    } else if(upload.status == UPLOAD_FILE_ABORTED) {

        if(numUploads < MAX_SIM_UPLOADS) {
            doCloseACFile(numUploads, true);
        }

        doReboot();

    }

    delay(0);
}

static void handleUploadDone()
{
    const char *ebuf = "ERROR";
    const char *dbuf = "DONE";
    char *buf = NULL;
    bool haveErrs = false;
    bool haveAC = false;
    int titStart = -1;
    int buflen  = strlen(wm.getHTTPSTART(titStart)) +  // includes </title>
                  STRLEN(myTitle)    +
                  strlen(wm.getHTTPSCRIPT()) +
                  strlen(wm.getHTTPSTYLE()) +
                  STRLEN(acul_part1) +
                  STRLEN(myHead)     +
                  STRLEN(acul_part3) +
                  STRLEN(myTitle)    +
                  STRLEN(acul_part5) +
                  STRLEN(acul_part8) +
                  1;

    for(int i = 0; i < numUploads; i++) {
        if(opType[i] > 0) {
            haveAC = true;
            if(!ACULerr[i]) {
                if(!check_for_new_sp()) {
                    haveAC = false;
                    ACULerr[i] = UPL_BADERR;
                    removeACFile(i);
                }
            }
            break;
        }
    }    

    if(!haveSD && numUploads) {
      
        buflen += (STRLEN(acul_part71) + strlen(acul_errs[1]));
        
    } else {

        for(int i = 0; i < numUploads; i++) {
            if(ACULerr[i]) haveErrs = true;
        }
        if(haveErrs) {
            buflen += STRLEN(acul_part71);
            for(int i = 0; i < numUploads; i++) {
                if(ACULerr[i]) {
                    buflen += getUploadFileNameLen(i);
                    buflen += 2; // :_
                    buflen += strlen(acul_errs[ACULerr[i]-1]);
                    buflen += 4; // <br>
                }
            }
        } else {
            buflen += strlen(wm.getHTTPSTYLEOK());
            buflen += STRLEN(acul_part7);
        }
        if(haveAC) {
            buflen += STRLEN(acul_part7a);
        }
    }

    buflen += 8;

    if(!(buf = (char *)malloc(buflen))) {
        buf = (char *)((!haveSD || haveErrs) ? ebuf : dbuf);
    } else {
        strcpy(buf, wm.getHTTPSTART(titStart));
        if(titStart >= 0) {
            strcpy(buf + titStart, myTitle);
            strcat(buf, "</title>");
        }
        strcat(buf, wm.getHTTPSCRIPT());
        strcat(buf, wm.getHTTPSTYLE());
        if(!haveErrs) {
            strcat(buf, wm.getHTTPSTYLEOK());
        }
        strcat(buf, acul_part1);
        strcat(buf, myHead);
        strcat(buf, acul_part3);
        strcat(buf, myTitle);
        strcat(buf, acul_part5);

        if(!haveSD && numUploads) {

            strcat(buf, acul_part71);
            strcat(buf, acul_errs[1]);
            
        } else {
            
            if(haveErrs) {
                strcat(buf, acul_part71);
                for(int i = 0; i < numUploads; i++) {
                    if(ACULerr[i]) {
                        char *t = getUploadFileName(i);
                        if(t) {
                            strcat(buf, t);
                        }
                        strcat(buf, ": ");
                        strcat(buf, acul_errs[ACULerr[i]-1]);
                        strcat(buf, "<br>");
                    }
                }
            } else {
                strcat(buf, acul_part7);
            }
            if(haveAC) {
                strcat(buf, acul_part7a);
            }
        }

        strcat(buf, acul_part8);
    }

    freeUploadFileNames();
    /* Pointless, we reboot
    numUploads = 0;
    for(int i = 0; i < MAX_SIM_UPLOADS; i++) {
        opType[i] = 0;
        ACULerr[i] = 0;
    }
    */
    
    wm.server->send(200, "text/html", buf);

    // Reboot required. Period.
    doReboot();
}

static bool openDataFileCallback()
{
    String fn = ".bin";
    
    if(!numUploads) {
        allocUplArrays();
    } else {
        return false;
    }

    haveACFile = openUploadFile(fn, acFile, numUploads, haveAC, opType[numUploads], ACULerr[numUploads]);

    return haveACFile;
}

static bool writeDataFileCallback(uint8_t *buf, size_t len)
{
    bool ret = false;
    if(haveACFile) {
        if(writeACFile(acFile, buf, len) != len) {
            doCloseACFile(numUploads, true);
            ACULerr[numUploads] = UPL_WRERR;
        } else {
            ret = true;
        }
    }
    return ret;
}

static void closeDataFileCallback(bool del)
{
    doCloseACFile(numUploads, del);
    
    if(!del && opType[numUploads] >= 0) {
        renameUploadFile(numUploads);
    }
    
    numUploads++;
}

bool idCFCallback(uint8_t *dbuf, size_t len)
{
    if(len > 4) {
        return !strncmp((char *)dbuf, CFMAGIC, 4);
    }

    return false;
}

int wifi_getIP(uint8_t& a, uint8_t& b, uint8_t& c, uint8_t& d)
{
    IPAddress myip;
    int ret = 0;

    switch(WiFi.getMode()) {
      case WIFI_MODE_STA:
          myip = WiFi.localIP();
          break;
      case WIFI_MODE_AP:
      case WIFI_MODE_APSTA:
          myip = WiFi.softAPIP();
          ret = 1;
          break;
      default:
          a = b = c = d = 0;
          return 2;
    }

    a = myip[0];
    b = myip[1];
    c = myip[2];
    d = myip[3];

    return ret;
}

// Check if String is a valid IP address
bool isIp(char *str)
{
    int segs = 0;
    int digcnt = 0;
    int num = 0;

    while(*str) {

        if(*str == '.') {

            if(!digcnt || (++segs == 4))
                return false;

            num = digcnt = 0;
            str++;
            continue;

        } else if((*str < '0') || (*str > '9')) {

            return false;

        }

        if((num = (num * 10) + (*str - '0')) > 255)
            return false;

        digcnt++;
        str++;
    }

    if(segs == 3) 
        return true;

    return false;
}

// String to IPAddress
static IPAddress stringToIp(char *str)
{
    int ip1, ip2, ip3, ip4;

    sscanf(str, "%d.%d.%d.%d", &ip1, &ip2, &ip3, &ip4);

    return IPAddress(ip1, ip2, ip3, ip4);
}

/*
 * Read parameter from server, for customhmtl input
 */

static bool isNumString(char *s)
{
    for( ; *s; ++s) {
        if(*s < '0' || *s > '9') return false;
    }
    return true;
}

static void getServerParam(const char *name, char *destBuf, size_t length, int minval, int maxval, int defaultVal)
{
    int i = defaultVal;
    memset(destBuf, 0, length + 1);
    strncpy(destBuf, wm.server->arg(name).c_str(), length);
    if(*destBuf) {
        if(isNumString(destBuf)) i = atoi(destBuf);
        else *destBuf = 0;
    }
    if(!*destBuf || i < minval || i > maxval) {
        sprintf(destBuf, "%d", defaultVal);
    }
}

static bool myisspace(char mychar)
{
    return (mychar == ' ' || mychar == '\n' || mychar == '\t' || mychar == '\v' || mychar == '\f' || mychar == '\r');
}

static bool myisgoodchar(char mychar)
{
    return ((mychar >= '0' && mychar <= '9') || (mychar >= 'a' && mychar <= 'z') || (mychar >= 'A' && mychar <= 'Z') || mychar == '-');
}

static char* strcpytrim(char* destination, const char* source, bool doFilter)
{
    char *ret = destination;
    
    while(*source) {
        if(!myisspace(*source) && (!doFilter || myisgoodchar(*source))) *destination++ = *source;
        source++;
    }
    
    *destination = 0;
    
    return ret;
}

static bool myisgoodcharMAC(char mychar)
{
    return ((mychar >= '0' && mychar <= '9') || (mychar >= 'a' && mychar <= 'f') || (mychar >= 'A' && mychar <= 'F') || mychar == ':');
}

static char* strcpytrimMAC(char* destination, const char* source)
{
    char *ret = destination;
    
    while(*source) {
        if(!myisspace(*source) && myisgoodcharMAC(*source)) *destination++ = *source;
        source++;
    }
    
    *destination = 0;
    
    return ret;
}

static void mystrcpy(char *sv, WiFiManagerParameter *el)
{
    strcpy(sv, el->getValue());
}

static void mystrcpyWiFiDelay(char *sv, WiFiManagerParameter *el)
{
    int a = atoi(el->getValue());
    if(a > 0 && a < 10) a = 10;
    else if(a > 99)     a = 99;
    else if(a < 0)      a = 0;
    sprintf(sv, "%d", a);
}

static void evalCB(char *sv, WiFiManagerParameter *el)
{
    *sv++ = (*(el->getValue()) == '0') ? '0' : '1';
    *sv = 0;
}

static void setCBVal(WiFiManagerParameter *el, char *sv)
{
    el->setValue((*sv == '0') ? "0" : "1");
}

#ifdef HAVE_MQTT
static void truncateUTF8(char *src)
{
    unsigned int i, e, slen = strlen(src);
    unsigned char c;

    for(i = 0; i < slen; i++) {
        c = (unsigned char)src[i];
        e = 0;
        if     (c >= 192 && c < 224)  e = 1;
        else if(c >= 224 && c < 240)  e = 2;
        else if(c >= 240 && c < 248)  e = 3;  // Invalid UTF8 >= 245, but consider 4-byte char anyway
        if(e) {
            if((i + e) >= slen) {
                src[i] = 0;
                return;
            }
            i += e;
        }
    }
}

static void strcpyutf8(char *dst, const char *src, unsigned int len)
{
    char *dest = dst;
    len--;  // leave room for 0
    while(*src && len--) {
        if(*src != '\'') *dst++ = *src;
        src++;
    }
    *dst = 0;
    truncateUTF8(dest);
}

static void mqttLooper()
{
    audio_loop();
}

static uint16_t a2i(char *p)
{
    unsigned int t;
    t = (*p++ - '0') * 1000;
    t += (*p++ - '0') * 100;
    t += (*p++ - '0') * 10;
    t += (*p - '0');

    return (uint16_t)t;
}
#endif

static bool mqttCallback(char *topic, byte *payload, unsigned int length)
{
    int i = 0, j, l, tblen = 0, ml = (length <= 255) ? length : 255;
    char tempBuf[256];
    const char *t;
    bool res = true;
    static const char *cmdList[] = {
      "\x0a\x00" "TIMETRAVEL",       // 0
      "\x05\x00" "EMPTY",            // 1
      "\x46\x00" "REFILL",           // 2   MQTT queued while busy
      "\x4d\x00" "MP_SHUFFLE_ON",    // 3   MQTT queued while busy
      "\x4e\x00" "MP_SHUFFLE_OFF",   // 4   MQTT queued while busy
      "\x07\x00" "MP_PLAY",          // 5
      "\x47\x00" "MP_STOP",          // 6   MQTT queued while busy
      "\x07\x00" "MP_NEXT",          // 7
      "\x07\x00" "MP_PREV",          // 8
      "\x0a\x00" "MP_FOLDER_",       // 9   MP_FOLDER_0..MP_FOLDER_9
      "\xcf\x01" "PLAY_DOOR_CLOSE",  // 10  +_L/_R    registered while off or busy, executed when possible
      "\xce\x01" "PLAY_DOOR_OPEN",   // 11  +_L/_R    registered while off or busy, executed when possible
      "\x08\x00" "PLAYKEY_",         // 12  PLAYKEY_1..PLAYKEY_9
      "\x47\x00" "STOPKEY",          // 13  queued while busy
      "\x27\x00" "INJECT_",          // 14
      "\x89\x01" "VOLUME_UP",        // 15
      "\x8b\x01" "VOLUME_DOWN",      // 16
      "\xab\x01" "VOLUME_SET_",      // 17  VOLUME_SET_0..VOLUME_SET_100
      "\xec\x01" "MP_REQSTATUS",     // 18  executed while off, queued while busy
      NULL
    };
    static const char *cmdList2[] = {
      "\x07" "PREPARE",          // 0
      "\x0a" "TIMETRAVEL",       // 1
      "\x07" "REENTRY",          // 2
      "\x08" "ABORT_TT",         // 3
      "\x05" "ALARM",            // 4
      "\x06" "WAKEUP",           // 5
      NULL
    };

    // Note: This might be called while we are in a
    // wait-delay-loop. Best to just set flags here
    // that are evaluated synchronously (=later).
    // Do not mess with display, input, etc.

    if(ml < 4)
        return false;

    if(topic) {
        char a;
        for(tblen = 0; (tblen < ml) && (a = *payload++); tblen++) {
            if(a >= 'a' && a <= 'z') a &= ~0x20;
            tempBuf[tblen] = a;
        }
        tempBuf[tblen] = 0;
    }

    if(topic && !strcmp(topic, "bttf/tcd/pub")) {

        #ifdef HAVE_MQTT

        // Commands from TCD

        while((t = cmdList2[i])) {
            j = *t++;
            if((tblen >= j) && !strncmp((const char *)tempBuf, t, j)) {
                break;
            }
            i++;          
        }

        if(!t)
            return false;

        switch(i) {
        case 0:
            // Prepare for TT. Comes at some undefined point,
            // an undefined time before the actual tt, and may
            // now come at all.
            // We disable our Screen Saver.
            // We don't ignore this if TCD is connected by wire,
            // because this signal does not come via wire.
            doPrepareTT = true;
            break;
        case 1:
            // Trigger Time Travel (if not running already)
            // Ignore command if TCD is connected by wire
            if(!TCDbyWire && (!(csf & CSF_TT)) && !dgBusy) {
                networkTimeTravel = true;
                networkReentry = networkAbort = false;
                if(tblen == 20) {
                    networkLead = a2i(&tempBuf[11]);
                    networkP1 = a2i(&tempBuf[16]);
                } else {
                    networkLead = ETTO_LEAD;
                    networkP1 = 6600;
                }
            }
            break;
        case 2:   // Re-entry
            // Start re-entry (if TT currently running)
            // Ignore command if TCD is connected by wire
            if(!TCDbyWire) {
                if(csf & CSF_TT) networkReentry = true;
                else networkTimeTravel = false;
            }
            break;
        case 3:   // Abort TT (eg. TCD fake-powered down during TT)
            // Ignore command if TCD is connected by wire
            // (mainly because this is no network-triggered TT)
            if(!TCDbyWire && ((csf & CSF_TT) || networkTimeTravel)) {
                networkAbort = true;
            }
            break;
        case 4:
            networkAlarm = true;
            // Eval this at our convenience
            break;
        case 5:
            doWakeup = true;
            break;
        }

        #endif
       
    } else if(!topic || !strcmp(topic, "bttf/dg/cmd")) {

        // User commands

        uint8_t k = 0;

        if(!topic) {

            // DB does not accept commands while busy.
            if(dgBusy)
                return false;

            i = *payload;
            j = *(payload + 1);
            if(j & 0x80) {
                unsigned int l = j & 0x7f;
                if(l > 99) { tempBuf[tblen++] = '1'; l -= 100; }
                if(l > 9)  { tempBuf[tblen++] = (l / 10) + '0'; }
                tempBuf[tblen++] = (l % 10) + '0';
            } else {
                if(i & 0x80) tempBuf[tblen++] = '_';
                tempBuf[tblen++] = j;
            }
            tempBuf[tblen] = 0;

            i &= 0x7f;
            if(i >= (sizeof(cmdList) / sizeof(cmdList[0])) - 1)
                return false;

            k = *cmdList[i];
            if(k & 0x20)
                return false;

            l = *(cmdList[i] + 1);

            j = 0;
          
        } else {

            while((t = cmdList[i])) {
                j = k = *t++;
                l = *t++;
                j &= 0x1f;
                #ifdef ESP32
                if((tblen >= j) && (*(uint32_t *)tempBuf == *(uint32_t *)t)) {
                    if(!strncmp((const char *)tempBuf+4, t+4, j-4)) {
                        break;
                    }
                }
                #else
                if((tblen >= j) && !strncmp((const char *)tempBuf, t, j)) {
                    break;
                }
                #endif
                i++;      
            }
    
            if(!t)
                return false;

            // Some MQTT commands are queued while busy
            if(dgBusy && (!(k & 0x40)))
                return false;
        }

        // Ignore (and don't even queue) during TT
        if((csf & CSF_TT) && (!(l & 0x01)))
            return false;

        // Ignore (and don't even queue) if off
        if((csf & CSF_OFF) && (!(k & 0x80)))
            return false;

        // What needs to be handled here:
        // - complete command parsing
        // - stuff to execute directly when fake power is off
        // All other stuff is translated into command and queued (and executed when on)
        // Note: Unlike FC/SID (where TTrunning is checked for each command), the queue
        // will categorically not be processed during timed sequences (= CSF_TT|CSF_ST|
        // CSF_STARTALM|CSF_REFILL|CSF_REFILLWA).
        // Stuff that needs to be executed immediately must be done here. Also, directly
        // executed stuff needs to deal with ssActive while queued stuff does this in
        // execute_remote_command().

        switch(i) {
        case 0:
            if(tblen > j+1 && tempBuf[j] == '_' && tempBuf[j+1] == 'L') {
                res = addCmdQueue(1000);
            } else {
                res = addCmdQueue(9999);
            }
            break;
        case 3:
        case 4:
            res = addCmdQueue((i == 3) ? 555 : 222);
            break;
        case 9:
            if(tblen > j && tempBuf[j] >= '0' && tempBuf[j] <= '9') {
                int f = tempBuf[j] - '0';
                if(mfstatus[f] == 1 || mfstatus[f] == -1) {
                    res = addCmdQueue(50 + f);
                } else res = false;
            } else res = false;
            break;
        case 10:
        case 11:
            #ifdef HAVE_DOORSWITCH
            // Commands ignored if "use door switches" enabled in CP
            // (would interfere with switch logic otherwise)
            if(!dsPlay) {
                if(check_only_when_tcd_off()) {
                    doPlayDoorSound = 0x0100 | (i - 10);
                    if(tblen > j+1 && tempBuf[j] == '_') {
                        if(tempBuf[j+1] == 'L')      doPlayDoorSound |= (1 << 1);
                        else if(tempBuf[j+1] == 'R') doPlayDoorSound |= (2 << 1);
                    }
                    doPlayDoorSoundNow = millis();
                } else res = false;
            } else res = false;
            #endif
            break;
        case 12:
            if(tblen > j && tempBuf[j] >= '1' && tempBuf[j] <= '9') {
                int k = tempBuf[j] - '0';
                if(have_key_sound(k)) {
                    res = addCmdQueue(500 + k);
                } else res = false;
            } else res = false;
            break;
        case 14:
            if(tblen > j) {
                res = addCmdQueue(atoi(tempBuf+j) | 0x80000000);
            }
            break;
        case 15:
            if(inc_vol()) {
                volWasChanged();
            }  else res = false;
            play_volchg();
            break;
        case 16:
            if(dec_vol()) {
                volWasChanged();
                play_volchg();
            } else res = false;
            break;
        case 17:
            if(tblen > j && tempBuf[j] >= '0' && tempBuf[j] <= '9') {
                int p = atoi(tempBuf+j);
                if(p >= 0 && p <= 100) {
                    aud_state.curVolume = (VOL_LEVELS - 1) * p / 100;
                    volWasChanged();
                    play_volchg();
                } else res = false;
            } else res = false;
            break;
        case 18:
            #ifdef HAVE_MQTT
            if(csf & (CSF_OFF|CSF_TT)) {
                mp_sendStatus(1);
            } else {
                res = addCmdQueue(1000 + i);
            }
            #endif
            break;
        case 5:
        case 7:
        case 8:
            if(!haveMusic) return false;
            // fall through
        default:
            res = addCmdQueue(1000 + i);
        }            
    }

    return res;
}

#ifdef HAVE_MQTT

#ifdef DG_DBG
#define MQTT_FAILCOUNT 6
#else
#define MQTT_FAILCOUNT 120
#endif

static void mqttPing()
{
    switch(mqttClient.pstate()) {
    case PING_IDLE:
        if(WiFi.status() == WL_CONNECTED) {
            if(!mqttPingNow || (millis() - mqttPingNow > mqttPingInt)) {
                mqttPingNow = millisNonZero();
                if(!mqttClient.sendPing()) {
                    // Mostly fails for internal reasons;
                    // skip ping test in that case
                    mqttDoPing = false;
                    mqttPingDone = true;  // allow mqtt-connect attempt
                }
            }
        }
        break;
    case PING_PINGING:
        if(mqttClient.pollPing()) {
            mqttPingDone = true;          // allow mqtt-connect attempt
            mqttPingNow = 0;
            mqttPingsExpired = 0;
            mqttPingInt = MQTT_SHORT_INT; // Overwritten on fail in reconnect
            // Delay re-connection for 5 seconds after first ping echo
            if(!(mqttReconnectNow = millis() - (mqttReconnectInt - 5000)))
                mqttReconnectNow--;
        } else if(millis() - mqttPingNow > 5000) {
            mqttClient.cancelPing();
            mqttPingNow = millisNonZero();
            mqttPingsExpired++;
            mqttPingInt = MQTT_SHORT_INT * (1 << (mqttPingsExpired / MQTT_FAILCOUNT));
            mqttReconnFails = 0;
        }
        break;
    } 
}

static bool mqttReconnect(bool force)
{
    bool success = false;

    if(useMQTT && (WiFi.status() == WL_CONNECTED)) {

        if(!mqttClient.connected()) {
    
            if(force || !mqttReconnectNow || (millis() - mqttReconnectNow > mqttReconnectInt)) {

                #ifdef DG_DBG
                Serial.println("MQTT: Attempting to (re)connect");
                #endif
    
                if(strlen(mqttUser)) {
                    success = mqttClient.connect(mqttUser, strlen(mqttPass) ? mqttPass : NULL);
                } else {
                    success = mqttClient.connect();
                }
    
                mqttReconnectNow = millisNonZero();
                
                if(!success) {
                    mqttRestartPing = true;  // Force PING check before reconnection attempt
                    mqttReconnFails++;
                    if(mqttDoPing) {
                        mqttPingInt = MQTT_SHORT_INT * (1 << (mqttReconnFails / MQTT_FAILCOUNT));
                    } else {
                        mqttReconnectInt = MQTT_SHORT_INT * (1 << (mqttReconnFails / MQTT_FAILCOUNT));
                    }
                    #ifdef DG_DBG
                    Serial.printf("MQTT: Failed to reconnect (%d)\n", mqttReconnFails);
                    #endif
                } else {
                    mqttReconnFails = 0;
                    mqttReconnectInt = MQTT_SHORT_INT;
                    #ifdef DG_DBG
                    Serial.println("MQTT: Connected to broker, waiting for CONNACK");
                    #endif
                }
    
                return success;
            } 
        }
    }
      
    return true;
}

static void mqttSubscribe()
{
    // Meant only to be called when connected!
    if(!mqttSubAttempted) {
        if(!mqttClient.subscribe("bttf/dg/cmd", "bttf/tcd/pub")) {
            #ifdef DG_DBG
            Serial.println("MQTT: Failed to subscribe to command topics");
            #endif
        }

        // Send out music player status as soon as possible
        mp_sendStatus(1);

        mqttSubAttempted = true;
    }
}

bool mqttConnected()
{
    return (useMQTT && (mqttClient.state() == MQTT_CONNECTED));
}

bool mqttPublish(const char *topic, const char *pl, unsigned int len)
{
    if(useMQTT) {
        return mqttClient.publish(topic, (uint8_t *)pl, len, false);
    }

    return true;
}

#ifdef DG_PROFILER
void debugOutput(const char *format, ...)
{
    va_list args;
    va_start(args, format);

    char buf[256];
    vsprintf(buf, format, args);
    
    if(useMQTT) {
        mqttPublish("bttf/dg/debug", buf, strlen(buf));
    } else {
        Serial.printf(buf);
    }

    va_end(args);
}
#endif

#endif
