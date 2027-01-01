/*
 * -------------------------------------------------------------------
 * Dash Gauges Panel
 * (C) 2023-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Dash-Gauges
 * https://dg.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * Main controller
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
#include <WiFi.h>
#include <Wire.h>

#include "dgdisplay.h"
#include "input.h"

#include "dg_main.h"
#include "dg_config.h"
#include "dg_audio.h"
#include "dg_wifi.h"

unsigned long powerupMillis = 0;
#ifdef DG_DBG
unsigned long debugTimer = 0;
#endif
#ifdef DG_PROFILER
static uint32_t oldCSF = 0;
#endif

// Gauges

// The gauges object
Gauges gauges = Gauges();

static uint8_t left_gauge_idle = 28;
static uint8_t center_gauge_idle = 28;
static uint8_t right_gauge_idle = 65;

static uint8_t left_gauge_empty = 0;
static uint8_t center_gauge_empty = 0;
static uint8_t right_gauge_empty = 0;

// The emptyLED object
static EmptyLED emptyLED = EmptyLED(0);

// The side switch
static DGButton sideSwitch = DGButton(SIDESWITCH_PIN,
    #if CB_VERSION < 4
    false,    // Switch is active HIGH (CB <= 1.03)
    false     // Disable internal pull-up resistor
    #else
    true,     // Switch is active LOW (CB 1.04+)
    true      // Enable internal pull-up resistor (doesn't have one though)
    #endif
);

static bool          isSSwitchPressed = false;
static bool          isSSwitchChange = false;

#define DG_BPRESSED  1
#define DG_BHELDS    2
#define DG_BHELDE    4
#define DG_BEHELDS   8
#define DG_BEHELDE   16
#define DG_BLOCKED   32
#define DG_BEHELDSI  64

// The tt button / TCD tt trigger
#define TT_DEBOUNCE      50  // tt button debounce time in ms
#define TT_PRESS_TIME   200  // tt button will register a short press
#define TT_HOLD_TIME   5000  // time in ms holding the tt button will count as a long press
#define TT_EHOLD_TIME 10000  // time in ms holding the button will count as an extra long press
static DGButton TTKey = DGButton(TT_IN_PIN,
    false,    // Button is active HIGH
    false     // Disable internal pull-up resistor
);
uint32_t ttBS = 0;

// "Button 1"
#define B1_DEBOUNCE     50   // button debounce time in ms
#define B1_PRESS_TIME  200   // button will register a short press
#define B1_HOLD_TIME  2000   // time in ms holding the button will count as a long press
#define B1_EHOLD_TIME 6000   // time in ms holding the button will count as an extra long press
static DGButton Button1 = DGButton(BUTTON1_PIN,
    false,    // Button is active HIGH
    false     // Disable internal pull-up resistor (non-existent on GPIO36 anyway)
);
uint32_t b1BS = 0;

static bool dsTTout = false;

// The door switches
#ifdef HAVE_DOORSWITCH
static DGButton doorSwitch = DGButton(DOOR_SWITCH_PIN,
    true,    // Switch is active LOW
    true     // Enable internal pull-up resistor (does not have one though)
);
static bool          isDSwitchPressed = false;
static bool          isDSwitchChange = false;
static unsigned long isDSwitchChangeNow = 0;
static bool          dsCloseOnClose = false;

static DGButton door2Switch = DGButton(DOOR2_SWITCH_PIN,
    true,    // Switch is active LOW
    true     // Enable internal pull-up resistor
);
static bool          isD2SwitchPressed = false;
static bool          isD2SwitchChange = false;
static unsigned long isD2SwitchChangeNow = 0;

// Doorswitches flags & status
bool                 dsPlay = false;
static bool          dsPlayO = false;
static bool          doorTCD = false;
static bool          dsPlayTCDO = false;
static bool          doorTCDS = true;
static unsigned long dsDelay = 0;
static unsigned long dsDelayC = 0;
static unsigned long dsNow = 0;
static unsigned long d2sNow = 0;
static unsigned long dsADelay = 0;
static unsigned long d2sADelay = 0;
static bool          dsOpen = false;
static bool          d2sOpen = false;
static bool          dsTimer = false;
static bool          d2sTimer = false;

static unsigned long lastDoorSoundNow = 0;
static int           lastDoorNum = 0;

uint16_t             doPlayDoorSound = 0;
unsigned long        doPlayDoorSoundNow = 0;
#endif

static unsigned long swInitNow = 0;

uint32_t csf = 0;

bool     showUpdAvail = true;

#define STARTUP_DELAY 2300
static unsigned long startupNow = 0;

#define REFILL_DELAY 1235
static unsigned long refillNow = 0;

static unsigned long autoRefill = 0;
static unsigned long autoMute = 0;

#define ALARM_DELAY 1000
static unsigned long startAlarmNow = 0;

static bool          sndAlmOnTT = true; // For suppressing alarm after TT
static unsigned long TTalarmDelay = 0;  // Delay for suppressed alarm (0=never)

#ifdef DG_DBG_BL
static uint16_t bi = 0;
#endif

#define SCASEG 11

bool networkTimeTravel = false;
bool networkReentry    = false;
bool networkAbort      = false;
bool networkAlarm      = false;
uint16_t networkLead   = ETTO_LEAD;
uint16_t networkP1     = 6600;

static bool tcdIsBusy  = false;
int         dgBusy     = 0;

static bool    spdIsGPS    = false;
static bool    spdIsRoR    = false;
static int16_t tcdSpeed    = -1;
static int16_t oldTCDSpeed = -1;

static bool useNM = false;
static bool tcdNM = false;

static bool useFPO = false;
static bool tcdFPO = false;
static bool doorTCDFPO = true;

static bool bttfnTT = true;

bool doPrepareTT = false;
bool doWakeup = false;

// Time travel status flags etc.
static unsigned long TTstart = 0;
static unsigned long TTfUpdNow = 0;
static unsigned long P0duration = ETTO_LEAD;
static unsigned long P1_maxtimeout = 10000;
static unsigned long TTfUpdLNow = 0;
static unsigned long TTfUpdCNow = 0; 
static unsigned long TTfUpdRNow = 0;
static unsigned long TTFIntL = 0;
static unsigned long TTFIntC = 0;
static unsigned long TTFIntR = 0;
static int           TTStepL = 1, TTStepC = 1, TTStepR = 1;
static bool          TTdrPri = true, TTdrPPo = true, TTdrRoe = true;
static bool          playTTsounds = true; // for stand-alone TT

// Durations of tt phases for stand-alone tt
#define TT_P1_TOTAL     8000
#define TT_P1_DELAY_P1  1400  
#define TT_P1_POINT88   1400
#define TT_P1_EXT       TT_P1_TOTAL - TT_P1_DELAY_P1
#define P0_DUR          TT_P1_POINT88  // acceleration phase (stand-alone)
#define P1_DUR_TCD      6600           // time tunnel phase (synced; overruled by TCD network commands) 
#define P1_DUR          TT_P1_EXT      // time tunnel phase (stand-alone)
#define P2_ALARM_DELAY  2000           // Delay for alarm after reentry (sync'd)
#define P2_ALARM_DLY_SA 2300           // Delay for alarm after reentry (stand-alone)

// Volume-factor for "travelstart" sounds
#define TT_SOUND_FACT 0.60f

bool         TCDbyWire  = false;
static bool  noETTOLead = false;

static bool          volchanged = false;
static unsigned long volchgnow = 0;

static unsigned long ssLastActivity = 0;
static unsigned long ssDelay = 0;
static unsigned long ssOrigDelay = 0;
static bool          ssActive = false;

static bool          nmOld = false;
static bool          fpoOld = false;

#define EMPTY_INTERVAL   (832/2)
static unsigned long emptyAlarmNow = 0;
static unsigned long emptyNow = 0;

static int           mprengauge = -1;
static bool          mprengaugetouched = false;

static unsigned long pdsNow = 0;
static int16_t       pdsSeg[3] = { 0 };

// BTTF network
#define BTTFN_VERSION              1
#define BTTFN_SUP_MC            0x80
#define BTTFN_SUP_ND            0x40
#define BTTFN_SUP_DB            0x20
#define BTTF_PACKET_SIZE          48
#define BTTF_DEFAULT_LOCAL_PORT 1338
#define BTTFN_POLL_INT          1200
#define BTTFN_RESPONSE_TO        700
#define BTTFN_KA_OFFSET            7
#define BTTFN_KA_INTERVAL  ((60+BTTFN_KA_OFFSET)*1000)
#define BTTFN_DATA_TO          17400
#define BTTFN_TYPE_ANY     0    // Any, unknown or no device
#define BTTFN_TYPE_FLUX    1    // Flux Capacitor
#define BTTFN_TYPE_SID     2    // SID
#define BTTFN_TYPE_PCG     3    // Dash Gauges
#define BTTFN_TYPE_VSR     4    // VSR
#define BTTFN_TYPE_AUX     5    // Aux (user custom device, Jukebox)
#define BTTFN_TYPE_REMOTE  6    // Futaba remote control
#define BTTFN_NOT_PREPARE  1
#define BTTFN_NOT_TT       2
#define BTTFN_NOT_REENTRY  3
#define BTTFN_NOT_ABORT_TT 4
#define BTTFN_NOT_ALARM    5
#define BTTFN_NOT_REFILL   6
#define BTTFN_NOT_FLUX_CMD 7
#define BTTFN_NOT_SID_CMD  8
#define BTTFN_NOT_PCG_CMD  9
#define BTTFN_NOT_WAKEUP   10
#define BTTFN_NOT_AUX_CMD  11
#define BTTFN_NOT_VSR_CMD  12
#define BTTFN_NOT_SPD      15
#define BTTFN_NOT_INFO     16
#define BTTFN_NOT_PDS      17
#define BTTFN_NOT_DATA     128 // bit only, not value
#define BTTFN_REMCMD_DOOR      100
#define BTTFN_REMCMD_KEEPALIVE 101
#define BTTFN_SSRC_NONE         0
#define BTTFN_SSRC_GPS          1
#define BTTFN_SSRC_ROTENC       2
#define BTTFN_SSRC_REM          3
#define BTTFN_SSRC_P0           4
#define BTTFN_SSRC_P1           5
#define BTTFN_SSRC_P2           6
#define BTTFN_TCDI1_NOREM   0x0001
#define BTTFN_TCDI1_NOREMKP 0x0002
#define BTTFN_TCDI1_EXT     0x0004
#define BTTFN_TCDI1_OFF     0x0008
#define BTTFN_TCDI1_NM      0x0010
#define BTTFN_TCDI2_BUSY    0x0001
uint32_t             (*t)(uint8_t *, uint32_t, uint32_t);
static const uint8_t BTTFUDPHD[4] = { 'B', 'T', 'T', 'F' };
static bool          useBTTFN = false;
static WiFiUDP       bttfUDP;
static UDP*          dgUDP;
static WiFiUDP       bttfMcUDP;
static UDP*          dgMcUDP;
static byte          BTTFUDPBuf[BTTF_PACKET_SIZE];
static byte          BTTFUDPTBuf[BTTF_PACKET_SIZE];
static unsigned long BTTFNUpdateNow = 0;
static unsigned long BTTFNTSRQAge = 0;
static unsigned long BTTFNLastCmdSent = 0;
static bool          BTTFNPacketDue = false;
static bool          BTTFNWiFiUp = false;
static uint8_t       BTTFNfailCount = 0;
static uint32_t      BTTFUDPID = 0;
static unsigned long lastBTTFNpacket = 0;
static unsigned long lastBTTFNKA = 0;
static unsigned long bttfnLastNotData = 0;
static unsigned long BTTFNstartPolling = 0;
static bool          BTTFNBootTO = false;
static bool          haveTCDIP = false;
static IPAddress     bttfnTcdIP;
static uint32_t      bttfnTCDSeqCnt = 0;
static uint32_t      bttfnTCDDataSeqCnt = 0;
static uint32_t      bttfnSessionID = 0;
int                  bttfnHaveTCDSSID = 0;
char                 TCDSSID[8] = { 0 };
uint8_t              TCDpwMarker = 0;
static uint8_t       bttfnReqStatus = 0x52; // Request capabilities, status, speed
static bool          TCDSupportsNOTData = false;
static bool          TCDSupportsCMDDOOR = false;
static bool          TCDSupportsSSID = false;
static bool          bttfnDataNotEnabled = false;
static bool          BTTFNstopGrowInt = false;
static uint32_t      tcdHostNameHash = 0;
static byte          BTTFMCBuf[BTTF_PACKET_SIZE];
static IPAddress     bttfnMcIP(224, 0, 0, 224);
static uint32_t      bttfnSeqCnt = 1;

static int      iCmdIdx = 0;
static int      oCmdIdx = 0;
static uint32_t commandQueue[16] = { 0 };

#ifdef ESP32
/*  "warning: taking address of packed member of 'struct <anonymous>' may 
 *  result in an unaligned pointer value"
 *  "GCC will issue this warning when accessing an unaligned member of 
 *  a packed struct due to the incurred penalty of unaligned memory 
 *  access. However, all ESP chips (on both Xtensa and RISC-V 
 *  architectures) allow for unaligned memory access and incur no extra 
 *  penalty."
 *  https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/migration-guides/release-5.x/5.0/gcc.html
 */
#define GET32(a,b)    *((uint32_t *)((a) + (b)))
#define SET32(a,b,c)  *((uint32_t *)((a) + (b))) = c
#else
#define GET32(a,b)          \
    (((a)[b])            |  \
    (((a)[(b)+1]) << 8)  |  \
    (((a)[(b)+2]) << 16) |  \
    (((a)[(b)+3]) << 24))   
#define SET32(a,b,c)                        \
    (a)[b]       = ((uint32_t)(c)) & 0xff;  \
    ((a)[(b)+1]) = ((uint32_t)(c)) >> 8;    \
    ((a)[(b)+2]) = ((uint32_t)(c)) >> 16;   \
    ((a)[(b)+3]) = ((uint32_t)(c)) >> 24; 
#endif

// Forward declarations ------

static void timeTravel(bool TCDtriggered, uint16_t P0Dur = P0_DUR, uint16_t P1Dur = 0);

static void setTTOUT(uint8_t stat);

static void execute_remote_command();
static void say_ip_address();
static bool switchMusicFolder(uint8_t nmf, bool isSetup = false);

static void startEmptyAlarm();
static void stopEmptyAlarm();
static bool checkGauges(bool doAlarm = true);

static void gauge_lights_on();
static void gauge_lights_off();

static void sideSwitch_scan();
static void sideSwitchLongPress();
static void sideSwitchLongPressStop();
#ifdef HAVE_DOORSWITCH
static void doorSwitch_scan();
static void dsScan();
static void doorSwitchLongPress();
static void doorSwitchLongPressStop();
static void door2SwitchLongPress();
static void door2SwitchLongPressStop();
static void play_door_snd(int doorNum, bool isOpen);
#endif
static void ttkeyScan();
static void TTKeyPressed();
static void TTKeyHeldStart();
static void TTKeyHeldEnd();
static void TTKeyEHeldStart();
static void TTKeyEHeldEnd();

static void Button1Scan();
static void Button1Pressed();
static void Button1HeldStart();
static void Button1HeldEnd();
static void Button1EHeldStart();
static void Button1EHeldEnd();

static void ssStart();
static void ssEnd();
static void ssRestartTimer();

static void prepareTT();
static void wakeup();

static void refill_plutonium();
static bool set_empty();
static void scra();

static void play_dvolchg();
static void waitAudioDone();

static uint8_t restrict_gauge_idle(int val, int minimum, int maximum, uint8_t def);
static uint8_t restrict_gauge_empty(int val, int minimum, int maximum, uint8_t def);

static bool bttfn_trigger_tt();
#ifdef HAVE_DOORSWITCH
static bool bttfn_send_door(bool doorOpen, int doorNum, unsigned long del);
#endif
static void bttfn_setup();
static void bttfn_loop_quick();

// Boot

void main_boot()
{
    // Preliminarily set optional TT-OUT to LOW
    #ifdef HAVE_DOORSWITCH
    pinMode(DOOR2_SWITCH_PIN, OUTPUT);
    digitalWrite(DOOR2_SWITCH_PIN, LOW);
    #endif
    
    // Setup pin for lights
    pinMode(BACKLIGHTS_PIN, OUTPUT);
    
    gauge_lights_off();
    
    // Set up "empty" LED
    emptyLED.begin(EMPTY_LED_PIN);

    // Init side switch
    sideSwitch.begin();
    sideSwitch.setTiming(50, 10, 50);
    sideSwitch.attachLongPressStart(sideSwitchLongPress);
    sideSwitch.attachLongPressStop(sideSwitchLongPressStop);
    sideSwitch_scan();
}

void main_boot2()
{
    int8_t gaugeIDA = 0, gaugeIDB = 0, gaugeIDC = 0;

    #ifdef HAVE_DOORSWITCH
    dsTTout = evalBool(settings.dsTTout);
    #else
    dsTTout = true;
    #endif
    
    // Init door switch(es)
    #ifdef HAVE_DOORSWITCH
    doorSwitch.begin();
    doorSwitch.setTiming(50, 10, 50);
    doorSwitch.attachLongPressStart(doorSwitchLongPress);
    doorSwitch.attachLongPressStop(doorSwitchLongPressStop);
    if(!dsTTout) {
        door2Switch.begin();
        door2Switch.setTiming(50, 10, 50);
        door2Switch.attachLongPressStart(door2SwitchLongPress);
        door2Switch.attachLongPressStop(door2SwitchLongPressStop);
    }
    doorSwitch_scan();
    #endif

    swInitNow = millis();
    
    gaugeIDA = atoi(settings.gaugeIDA);
    gaugeIDB = atoi(settings.gaugeIDB);
    gaugeIDC = atoi(settings.gaugeIDC);
      
    gauges.begin(gaugeIDA, gaugeIDB, gaugeIDC);
    
    gauges.off();

    gauges.setValuePercent(0, 0);
    gauges.setValuePercent(1, 0);
    gauges.setValuePercent(2, 0);    
}

void main_setup()
{
    int temp;
    unsigned long tempu;
    
    Serial.println("Dash Gauges version " DG_VERSION " " DG_VERSION_EXTRA);

    if(gauges.supportVariablePercentage(0)) {
        left_gauge_idle = restrict_gauge_idle(atoi(settings.lIdle), 0, 100, DEF_L_GAUGE_IDLE);
        left_gauge_empty = restrict_gauge_empty(atoi(settings.lEmpty), 0, left_gauge_idle, DEF_L_GAUGE_EMPTY);
        if(left_gauge_empty >= left_gauge_idle) { left_gauge_idle = DEF_L_GAUGE_IDLE; left_gauge_empty = DEF_L_GAUGE_EMPTY; }
        TTdrPri = evalBool(settings.drPri);
    } else {
        left_gauge_idle = 100;
        left_gauge_empty = 0;
        TTdrPri = true;
    }

    if(gauges.supportVariablePercentage(1)) {
        center_gauge_idle = restrict_gauge_idle(atoi(settings.cIdle), 0, 100, DEF_C_GAUGE_IDLE);
        center_gauge_empty = restrict_gauge_empty(atoi(settings.cEmpty), 0, center_gauge_idle, DEF_C_GAUGE_EMPTY);
        if(center_gauge_empty >= center_gauge_idle) { center_gauge_idle = DEF_C_GAUGE_IDLE; center_gauge_empty = DEF_C_GAUGE_EMPTY; }
        TTdrPPo = evalBool(settings.drPPo);
    } else {
        center_gauge_idle = 100;
        center_gauge_empty = 0;
        TTdrPPo = true;
    }

    if(gauges.supportVariablePercentage(2)) {
        right_gauge_idle = restrict_gauge_idle(atoi(settings.rIdle), 0, 100, DEF_R_GAUGE_IDLE);
        right_gauge_empty = restrict_gauge_empty(atoi(settings.rEmpty), 0, right_gauge_idle, DEF_R_GAUGE_EMPTY);
        if(right_gauge_empty >= right_gauge_idle) { right_gauge_idle = DEF_R_GAUGE_IDLE; right_gauge_empty = DEF_R_GAUGE_EMPTY; }
        TTdrRoe = evalBool(settings.drRoe);
    } else {
        right_gauge_idle = 100;
        right_gauge_empty = 0;
        TTdrRoe = true;
    }

    // Thresholds for digital gauges
    gauges.setBinGaugeThreshold(0, atoi(settings.lThreshold));
    gauges.setBinGaugeThreshold(1, atoi(settings.cThreshold));
    gauges.setBinGaugeThreshold(2, atoi(settings.rThreshold));

    // Other options
    sndAlmOnTT = !evalBool(settings.SEA);
    temp = atoi(settings.SEAdelay);
    if(temp < 0) temp = 0;
    else if(temp > 360) temp = 360;
    TTalarmDelay = temp * 1000;
    ssDelay = ssOrigDelay = atoi(settings.ssTimer) * 60 * 1000;    
    useNM = evalBool(settings.useNM);
    useFPO = evalBool(settings.useFPO);
    bttfnTT = true; //evalBool(settings.bttfnTT);

    #ifdef HAVE_DOORSWITCH
    dsPlay = evalBool(settings.dsPlay);
    dsPlayO = evalBool(settings.dsPlayO);
    doorTCD = evalBool(settings.dsPlayTCD);
    dsPlayTCDO = evalBool(settings.dsPlayTCDO);
    doorTCDS = evalBool(settings.dsPlayTCDS);
    dsCloseOnClose = evalBool(settings.dsCOnC);
    temp = atoi(settings.dsDelay);
    if(temp < 0) temp = 0;
    else if(temp > 5000) temp = 5000;
    dsDelay = temp;
    temp = atoi(settings.dsDelayC);
    if(temp < 0) temp = 0;
    else if(temp > 5000) temp = 5000;
    dsDelayC = temp;
    #endif
    
    temp = atoi(settings.autoRefill);
    if(temp < 0) temp = 0;
    else if(temp > 360) temp = 360;
    autoRefill = temp * 1000;
    temp = atoi(settings.autoMute);
    if(temp < 0) temp = 0;
    else if(temp > 360) temp = 360;
    autoMute = temp * 1000;

    // Determine if Time Circuits Display is connected
    // by wire and therefore is source of GPIO tt trigger
    TCDbyWire = evalBool(settings.TCDpresent);
    noETTOLead = evalBool(settings.noETTOLead);

    // Set up TT button / TCD trigger
    TTKey.begin();
    TTKey.attachPress(TTKeyPressed);
    if(!TCDbyWire) {
        // If we have a physical button, we need
        // reasonable values for debounce and press
        TTKey.setTiming(TT_DEBOUNCE, TT_PRESS_TIME, TT_HOLD_TIME, TT_EHOLD_TIME);
        TTKey.attachLongPressStart(TTKeyHeldStart);
        TTKey.attachLongPressStop(TTKeyHeldEnd);
        TTKey.attachELongPressStart(TTKeyEHeldStart);
        TTKey.attachELongPressStop(TTKeyEHeldEnd);
    } else {
        // If the TCD is connected, we can go more to the edge
        TTKey.setTiming(5, 50, 100000);
        // Long/ELong press ignored when TCD is connected
    }

    // Set up Button 1
    Button1.begin();
    Button1.attachPress(Button1Pressed);
    Button1.attachLongPressStart(Button1HeldStart);
    Button1.attachLongPressStop(Button1HeldEnd);
    Button1.attachELongPressStart(Button1EHeldStart);
    Button1.attachELongPressStop(Button1EHeldEnd);
    Button1.setTiming(B1_DEBOUNCE, B1_PRESS_TIME, B1_HOLD_TIME, B1_EHOLD_TIME);

    // Invoke audio file installer if SD content qualifies
    #ifdef DG_DBG
    Serial.println("Probing for audio files on SD");
    #endif
    if(check_NSPA()) {
        showWaitSequence();
        dgBusy = 1;  // Force MP "off" state, if state happens to be sent
        if(prepare_install_sp()) {
            int oldVol = aud_state.curVolume;
            if(!oldVol) aud_state.curVolume = DEFAULT_VOLUME;
            play_file("/_installing.mp3", PA_ALLOWSD);
            waitAudioDone();
            aud_state.curVolume = oldVol;
        }
        do_install_sp();
        // We never return here. The ESP is rebooted.
    }

    if(!haveSoundPack) {
        #ifdef DG_DBG
        Serial.println("Current audio data not installed");
        #endif
        emptyLED.specialSignal(DGSEQ_NOAUDIO);
        while(!emptyLED.specialDone()) {
            mydelay(100);
        }
    } else if(showUpdAvail && updateAvailable()) {
        emptyLED.specialSignal(DGSEQ_UPDAVAIL);
        while(!emptyLED.specialDone()) {
            mydelay(100);
        }
    }

    // Init music player (don't check for SD here)
    // Find gauge capable of displaying mp init progress
    for(mprengauge = 2; mprengauge >= 0 ; mprengauge--) {
       if(gauges.supportVariablePercentage(mprengauge))
           break;
    }
    switchMusicFolder(musFolderNum, true);
        
    // Reset gauges to idle percentages
    gauges.setValuePercent(0, left_gauge_idle);
    gauges.setValuePercent(1, center_gauge_idle);
    gauges.setValuePercent(2, right_gauge_idle);

    // Set busy to avoid premature bttfn messages
    dgBusy++;

    // Initialize BTTF network
    bttfn_setup();
    bttfn_loop();

    // Init side and door switch position
    // Do not trigger event until NEXT change
    if((tempu = millis() - swInitNow) < 60) {
        delay(60 - tempu);
    }
    sideSwitch_scan();
    isSSwitchChange = false;
    #ifdef HAVE_DOORSWITCH
    doorSwitch_scan();
    isDSwitchChange = false;
    isD2SwitchChange = false;
    #endif

    #ifdef DG_DBG
    Serial.println("main_setup() done");
    #endif

    // If "Follow TCD fake power" is set,
    // stay silent and dark

    if(useBTTFN && useFPO && (WiFi.status() == WL_CONNECTED)) {

        csf |= CSF_OFF;
        tcdFPO = fpoOld = doorTCDFPO = true;

        Serial.println("Waiting for TCD fake power on");

    } else {

        // Otherwise boot:
        csf &= ~CSF_OFF;
        
        // Play startup
        gauge_lights_on();

        csf |= CSF_ST;
        startupNow = millis();
        
        ssRestartTimer();

    }

    // Unset busy
    dgBusy--;
}

void main_loop()
{
    unsigned long now = millis();

    // Execute scheduled digital gauge changes
    gauges.loop();

    // Scan door switches
    #ifdef HAVE_DOORSWITCH
    dsScan();
    #endif

    #ifdef DG_PROFILER
    #define PROFLAGS (CSF_OFF|CSF_REFILL|CSF_REFILLWA|CSF_STARTALM|CSF_ST|CSF_TT)
    if((csf & PROFLAGS) != oldCSF) {
        debugOutput("1: CSF 0x%x (prev: 0x%x)\n", (csf & PROFLAGS), oldCSF);
        oldCSF = csf & PROFLAGS;
    }
    #endif

    // Follow TCD fake power
    if(useFPO && (tcdFPO != fpoOld)) {
        if((fpoOld = tcdFPO)) {

            // Power off:
            csf |= CSF_OFF;

            // Clear all sequences
            csf &= ~(CSF_TT|CSF_EXTTT|CSF_ST|CSF_STARTALM|CSF_EALM|CSF_DELAYEDALM|CSF_REFILL|CSF_REFILLWA);

            stopEmptyAlarm();
            gauges.off(); 
            gauge_lights_off();

            mp_stop(true);
            if(!playingDoor) {
                stopAudio();
                flushDelayedSave();
            }

            // FIXME - anything else?
            
        } else {

            // Power on: 
            csf &= ~CSF_OFF;

            #ifdef HAVE_MQTT
            mp_sendStatus();
            #endif

            // Check if autoRefill timer ran out during our "off" period
            if(autoRefill && (csf & CSF_EMPTY) && (millis() - emptyNow >= autoRefill)) {
                // If so, refill
                gauges.setValuePercent(0, left_gauge_idle);
                gauges.setValuePercent(1, center_gauge_idle);
                gauges.setValuePercent(2, right_gauge_idle);
                csf &= ~CSF_EMPTY;
            }

            ssRestartTimer();
            ssActive = false;

            // Turn on lights
            gauge_lights_on();

            networkTimeTravel = false;
            doPrepareTT = false;
            doWakeup = false;
            isSSwitchChange = false;

            csf |= CSF_ST;
            startupNow = millis();
            
            // FIXME - anything else?
 
        }
    }

    #ifdef DG_PROFILER
    if(((csf & PROFLAGS) != oldCSF) || doPrepareTT || networkTimeTravel) {
        debugOutput("2: CSF 0x%x (prev: 0x%x)   doPrep %d  nwTT %d  TCDwire %d\n", (csf & PROFLAGS), oldCSF, doPrepareTT, networkTimeTravel, TCDbyWire);
        oldCSF = csf & PROFLAGS;
    }
    #endif

    // Eval flags set in handle_tcd_notification
    if(doPrepareTT) {
        doPrepareTT = false;
        if(!(csf & (CSF_OFF|CSF_TT))) {
            prepareTT();
        }
    }
    if(doWakeup) {
        doWakeup = false;
        if(!(csf & (CSF_OFF|CSF_TT))) {
            wakeup();
        }
    }

    // Timers
    if(!(csf & CSF_OFF)) {
        // Turn display on after startup delay
        if((csf & CSF_ST) && (millis() - startupNow >= STARTUP_DELAY)) {
            csf &= ~CSF_ST;
            gauges.on();
            if(checkGauges()) {    // Check if empty, and trigger alarm if so
                play_file("/startup.mp3", PA_INTRMUS|PA_ALLOWSD);
            }
            isSSwitchChange = false;
        }
        // Start alarm (after delay to give gauges time to go to 0)
        if((csf & CSF_STARTALM) && (millis() - startAlarmNow >= ALARM_DELAY)) {
            startEmptyAlarm();
            csf &= ~(CSF_STARTALM|CSF_EALM);
        }
        // Initiate refill after audio has finished
        if((csf & CSF_REFILLWA) && (!playingEmpty || checkAudioDone())) {
            csf &= ~CSF_REFILLWA;
            play_file("/refill.mp3", PA_INTRMUS|PA_ALLOWSD, 0.6f);
            if(!ssActive) {
                csf |= CSF_REFILL;
                refillNow = millis();
            }
        }
        // Update gauges after refill (sound-sync'd)
        if((csf & CSF_REFILL) && (millis() - refillNow >= REFILL_DELAY)) {
            csf &= ~CSF_REFILL;
            gauges.UpdateAll();
        }
        if(!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            if((csf & CSF_EMPTY) && autoRefill &&  (millis() - emptyNow >= autoRefill)) {
                refill_plutonium();
            }
            if(autoMute && playingEmpty && (millis() - emptyAlarmNow >= autoMute)) {
                stopAudioAtLoopEnd();
            }
            if((csf & CSF_DELAYEDALM) && (millis() - emptyNow >= TTalarmDelay)) {
                csf &= ~CSF_DELAYEDALM;
                startEmptyAlarm();
            }
        }
    }

    // Side switch handling
    // Switch scanned below in ttkeyscan()
    // Switch status changes deleted after OFF, TT, ST
    // Switch status changes eval'd after StartAlarm, Refill(wa)
    if(!(csf & (CSF_OFF|CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
        if(isSSwitchChange) {       // don't care about isSSwitchPressed
            if(ssActive) {
                ssEnd();
            } else if(csf & CSF_EMPTY) {
                refill_plutonium();
            } else {
                if(set_empty()) {
                    if(b1BS & DG_BEHELDSI) csf |= CSF_EALM;  
                }
                b1BS &= ~DG_BEHELDSI;
            }
            isSSwitchChange = false;
            ssRestartTimer();
        }
    }

    // Door switch/sound handling
    #ifdef HAVE_DOORSWITCH
    now = millis();
    if(dsTimer && now - dsNow >= dsADelay) {
        // delay door sound by max 500ms, otherwise effect is lost and we skip it
        if(now - dsNow <= dsADelay + 500) {
            play_door_snd(1, dsOpen);
        }
        dsTimer = false;
    }
    if(d2sTimer && now - d2sNow >= d2sADelay) {
        // delay door sound by max 500ms, otherwise effect is lost and we skip it
        if(now - d2sNow <= d2sADelay + 500) {
            play_door_snd(2, d2sOpen);
        }
        d2sTimer = false;
    }
    
    if(dsPlay && isDSwitchChange) {
        dsOpen = (isDSwitchPressed != dsCloseOnClose);
        if(check_only_when_tcd_off()) {
            unsigned long del = dsOpen ? dsDelay : dsDelayC;
            if(!bttfn_send_door(dsOpen, 1, del)) {
                if(!(csf & CSF_REFILLWA)) {
                    unsigned long timePassed = now - isDSwitchChangeNow;
                    if(del && (del > timePassed + 100)) {
                        dsTimer = true;
                        dsADelay = del;
                        dsNow = isDSwitchChangeNow;
                    } else if(timePassed < 500) {
                        play_door_snd(1, dsOpen);
                    }
                }
            }
        }
        isDSwitchChange = false;
    }
    
    if(dsPlay && isD2SwitchChange) {
        d2sOpen = (isD2SwitchPressed != dsCloseOnClose);
        if(check_only_when_tcd_off()) {
            unsigned long del = d2sOpen ? dsDelay : dsDelayC;
            if(!bttfn_send_door(d2sOpen, 2, del)) {
                if(!(csf & CSF_REFILLWA)) {
                    unsigned long timePassed = now - isD2SwitchChangeNow;
                    if(del && (del > timePassed + 100)) {
                        d2sTimer = true;
                        d2sADelay = del;
                        d2sNow = isD2SwitchChangeNow;
                    } else if(timePassed < 500) {
                        play_door_snd(2, d2sOpen);
                    }
                }
            }
        }
        isD2SwitchChange = false;
    }
    
    // Eval MQTT/DB command
    if(!dsPlay && doPlayDoorSound) {
        if(check_only_when_tcd_off()) {
            // Play with max 500ms delay, otherwise skip - effect is lost
            if(millis() - doPlayDoorSoundNow < 500) {
                bool dop = !!(doPlayDoorSound & 0x01);
                int  dnm = (doPlayDoorSound >> 1) & 0x03;
                if(!bttfn_send_door(dop, dnm, 0)) {
                    // Door sound is lowest prio, play_door_snd aborts if sound currently played
                    if(!(csf & CSF_REFILLWA)) {
                        play_door_snd(dnm, dop);
                    }
                }
            }
        }
        doPlayDoorSound = 0;
    }
    #endif

    // Button 1 evaluation
    // All functions valid regardless of fake power.
    Button1Scan();
    if(b1BS & DG_BEHELDE) {
        if(b1BS & DG_BLOCKED) {
            b1BS &= ~DG_BLOCKED;
        } else if(!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            if(b1BS & DG_BEHELDSI) {
                bool ocm = carMode;
                carMode = !carMode;
                if(!*settings.cm_ssid) carMode = false;
                if(ocm != carMode) {
                    saveCarMode();
                    prepareReboot();
                    delay(1000);
                    esp_restart();
                }
            }
        }
        b1BS &= ~(DG_BEHELDSI|DG_BEHELDE|DG_BPRESSED);
    } else if(b1BS & DG_BEHELDS) {
        b1BS &= ~DG_BEHELDS;
        if(!(b1BS & DG_BLOCKED) && !(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            b1BS |= DG_BEHELDSI;
            play_file("/buttonel.mp3", PA_INTRMUS|PA_ALLOWSD);
        } else {
            b1BS |= DG_BLOCKED;
        }
    } else if(b1BS & DG_BHELDE) {
        b1BS &= ~(DG_BHELDE|DG_BPRESSED);
        if(b1BS & DG_BLOCKED) {
            b1BS &= ~DG_BLOCKED;
        } else if(!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            // Say IP address
            flushDelayedSave();
            say_ip_address();
        }
    } else if(b1BS & DG_BHELDS) {
        b1BS &= ~DG_BHELDS;
        if(!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            play_file("/buttonl.mp3", PA_INTRMUS|PA_ALLOWSD);
        } else {
            b1BS |= DG_BLOCKED;
        }
    } else if(b1BS & DG_BPRESSED) {
        b1BS &= ~DG_BPRESSED;
        if(!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            // WiFi re-connect / restart from Power Save
            bool wasActiveM = false, waitShown = false;
            if(wifiOnWillBlock()) {
                wasActiveM = mp_stop();
                stopAudio();
                showWaitSequence();
                waitShown = true;
                flushDelayedSave();
            }
            // Enable WiFi / even if in AP mode / with CP
            wifiOn(0, true, false);
            if(waitShown) endWaitSequence();
            // Restart mp if active before
            if(wasActiveM) mp_play();
        }
    }

    // TT button evaluation
    ttkeyScan();  // Scans tt key and sideswitch
    if(ttBS & DG_BEHELDE) {
        ttBS &= ~(DG_BEHELDE|DG_BPRESSED);
        if(ttBS & DG_BLOCKED) {
            ttBS &= ~DG_BLOCKED;
        } else {
            scra();
        }
    } else if(ttBS & DG_BEHELDS) {
        ttBS &= ~DG_BEHELDS;
        if(!(ttBS & DG_BLOCKED) && !(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            play_file("/buttonel.mp3", PA_INTRMUS|PA_ALLOWSD);
        } else {
            ttBS |= DG_BLOCKED;
        }
    } else if(ttBS & DG_BHELDE) {
        ttBS &= ~(DG_BHELDE|DG_BPRESSED);
        if(ttBS & DG_BLOCKED) {
            ttBS &= ~DG_BLOCKED;
        } else {
            ssEnd();
            // unlock gaugeType in Web Portal
            gaugeTypeLocked = false;
        }
    } else if(ttBS & DG_BHELDS) {
        ttBS &= ~DG_BHELDS;
        if(!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            play_file("/buttonl.mp3", PA_INTRMUS|PA_ALLOWSD);
        } else {
            ttBS |= DG_BLOCKED;
        }
    } else if(ttBS & DG_BPRESSED) {
        ttBS &= ~DG_BPRESSED;
        if(!(csf & (CSF_OFF|CSF_TT))) {
            if(!TCDbyWire && ssActive) {
                // First button press when ss is active only deactivates ss
                ssEnd();
            } else {
                if(TCDbyWire) {
                    ssEnd();
                }
                if(TCDbyWire || !bttfnTT || !bttfn_trigger_tt()) {
                    // P0 parm ignored for stand-alone TT
                    timeTravel(TCDbyWire, noETTOLead ? 0 : ETTO_LEAD);
                }
            }
        }
    }

    #ifdef DG_PROFILER
    if(((csf & PROFLAGS) != oldCSF) || networkTimeTravel || networkAbort) {
        debugOutput("3: CSF 0x%x (prev: 0x%x)   nwTT %d nwAB %d\n", (csf & PROFLAGS), oldCSF, networkTimeTravel, networkAbort);
        oldCSF = csf & PROFLAGS;
    }
    #endif

    // Check for BTTFN/MQTT-induced TT
    if(networkTimeTravel) {
        networkTimeTravel = false;
        if(!(csf & (CSF_OFF|CSF_TT))) {
            if(!networkAbort) {
                ssEnd();
                timeTravel(true, networkLead, networkP1);
            }
        }
    }

    now = millis();

    // The time travel sequences
    
    if(csf & CSF_TT) {

        if(csf & CSF_EXTTT) {

            // ***********************************************************************************
            // TT triggered by TCD (BTTFN, MQTT or GPIO) *****************************************
            // ***********************************************************************************

            if(csf & CSF_TTP0) {  // Acceleration - runs for ETTO_LEAD ms by default

                if(!networkAbort && (now - TTstart < P0duration)) {

                    // Nothing.
                             
                } else if(networkAbort) {

                    // If we are aborted in P0,
                    // the entire TT is over for us.
                    // No need for CheckGauges(), TT init refilled.
                    csf &= ~(CSF_TTP0|CSF_TT|CSF_EXTTT|CSF_EALM);
                    ssRestartTimer();
                    setTTOUT(LOW);
                    isSSwitchChange = false;
                    
                    #ifdef DG_PROFILER
                    debugOutput("P0 Abort: CSF 0x%x (prev: 0x%x)\n", (csf & PROFLAGS), oldCSF);
                    oldCSF = csf & PROFLAGS;
                    networkAbort = false;
                    #endif

                } else {

                    csf &= ~CSF_TTP0;
                    csf |= CSF_TTP1;
                    TTstart = TTfUpdLNow = TTfUpdCNow = TTfUpdRNow = now;
                    setTTOUT(HIGH);

                    #ifdef DG_PROFILER
                    debugOutput("P1 Init: CSF 0x%x (prev: 0x%x)\n", (csf & PROFLAGS), oldCSF);
                    oldCSF = csf & PROFLAGS;
                    #endif

                }
            }

            if(csf & CSF_TTP1) {  // Peak/"time tunnel" - ends with pin going LOW or BTTFN/MQTT "REENTRY" (or a long timeout)

                if(((!TCDbyWire && !networkReentry && !networkAbort) || 
                    (TCDbyWire && digitalRead(TT_IN_PIN)))               &&
                   (millis() - TTstart < P1_maxtimeout) ) {

                    bool doUpd = false;
                    
                    if(TTdrPri && TTFIntL && (now - TTfUpdLNow >= TTFIntL)) {
                        int t = gauges.getValuePercent(0);
                        if(t >= left_gauge_empty + TTStepL) t -= TTStepL;
                        else t = left_gauge_empty;
                        gauges.setValuePercent(0, t);
                        TTfUpdLNow = now;
                        doUpd = true;
                    }
                    if(TTdrPPo && TTFIntC && (now - TTfUpdCNow >= TTFIntC)) {
                        int t = gauges.getValuePercent(1);
                        if(t >= center_gauge_empty + TTStepC) t -= TTStepC;
                        else t = center_gauge_empty;
                        gauges.setValuePercent(1, t);
                        TTfUpdCNow = now;
                        doUpd = true;
                    }
                    if(TTdrRoe && TTFIntR && (now - TTfUpdRNow >= TTFIntR)) {
                        int t = gauges.getValuePercent(2);
                        if(t >= right_gauge_empty + TTStepR) t -= TTStepR;
                        else t = right_gauge_empty;
                        gauges.setValuePercent(2, t);
                        TTfUpdRNow = now;
                        doUpd = true;
                    }
                    if(doUpd) {
                        gauges.UpdateAll();
                    }
                    
                } else {

                    csf &= ~CSF_TTP1;
                    csf |= CSF_TTP2;

                    // P1 ends with empty; even if we were aborted in P1.
                    // There is no "half empty".
                    gauges.setValuePercent(0, left_gauge_empty);
                    gauges.setValuePercent(1, center_gauge_empty);
                    gauges.setValuePercent(2, right_gauge_empty);
                    gauges.UpdateAll();

                    setTTOUT(LOW);
                    
                    TTstart = now;
                    
                }
            }

            if(csf & CSF_TTP2) {  // Reentry - up to us

                if(networkAbort || (now - TTstart > P2_ALARM_DELAY)) {

                    csf &= ~(CSF_TTP2|CSF_TT|CSF_EXTTT|CSF_EALM);
                    checkGauges(sndAlmOnTT);
                    ssRestartTimer();
                    setTTOUT(LOW);
                    isSSwitchChange = false;
                    makeEES();
                    #ifdef DG_PROFILER
                    networkAbort = false;
                    #endif

                }
            }
          
        } else {

            // ****************************************************************************
            // TT triggered by button (if TCD not connected) or MQTT **********************
            // ****************************************************************************
          
            if(csf & CSF_TTP0) {  // Acceleration - runs for P0_DUR ms

                if(now - TTstart < P0_DUR) {

                    // Nothing.
                             
                } else {

                    csf &= ~CSF_TTP0;
                    csf |= CSF_TTP1;
                    TTstart = TTfUpdLNow = TTfUpdCNow = TTfUpdRNow = now;
                    setTTOUT(HIGH);
                    
                }
            }
            
            if(csf & CSF_TTP1) {  // Peak/"time tunnel" - runs for P1_DUR ms

                if(now - TTstart < P1_DUR) {

                    bool doUpd = false;
                    
                    if(TTdrPri && TTFIntL && (now - TTfUpdLNow >= TTFIntL)) {
                        int t = gauges.getValuePercent(0);
                        if(t >= left_gauge_empty + TTStepL) t -= TTStepL;
                        else t = left_gauge_empty;
                        gauges.setValuePercent(0, t);
                        TTfUpdLNow = now;
                        doUpd = true;
                    }
                    if(TTdrPPo && TTFIntC && (now - TTfUpdCNow >= TTFIntC)) {
                        int t = gauges.getValuePercent(1);
                        if(t >= center_gauge_empty + TTStepC) t -= TTStepC;
                        else t = center_gauge_empty;
                        gauges.setValuePercent(1, t);
                        TTfUpdCNow = now;
                        doUpd = true;
                    }
                    if(TTdrRoe && TTFIntR && (now - TTfUpdRNow >= TTFIntR)) {
                        int t = gauges.getValuePercent(2);
                        if(t >= right_gauge_empty + TTStepR) t -= TTStepR;
                        else t = right_gauge_empty;
                        gauges.setValuePercent(2, t);
                        TTfUpdRNow = now;
                        doUpd = true;
                    }
                    if(doUpd) {
                        gauges.UpdateAll();
                    }
                    
                } else {

                    if(playTTsounds) {
                        play_file("/timetravel.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
                    }

                    csf &= ~CSF_TTP1;
                    csf |= CSF_TTP2;
                    gauges.setValuePercent(0, left_gauge_empty);
                    gauges.setValuePercent(1, center_gauge_empty);
                    gauges.setValuePercent(2, right_gauge_empty);
                    gauges.UpdateAll();
                    setTTOUT(LOW);
                    TTstart = now;
                    
                }
            }

            if(csf & CSF_TTP2) {    // Reentry - up to us

                if(now - TTstart > P2_ALARM_DLY_SA) {

                    csf &= ~(CSF_TTP2|CSF_TT|CSF_EXTTT|CSF_EALM);
                    checkGauges();
                    ssRestartTimer();
                    isSSwitchChange = false;
                    makeEES();

                }
            }
          
        }
    }

    // Follow TCD night mode
    if(useNM && (tcdNM != nmOld)) {
        if(tcdNM) {
            // NM on: Set Screen Saver timeout to 10 seconds
            ssDelay = 10 * 1000;
            csf |= CSF_NM;
        } else {
            // NM off: End Screen Saver; reset timeout to old value
            ssEnd();  // Doesn't do anything if fake power is off
            ssDelay = ssOrigDelay;
            csf &= ~CSF_NM;
        }
        nmOld = tcdNM;
    }

    // Execute remote commands from TCD or MQTT
    if(!(csf & CSF_OFF)) {
        execute_remote_command();
    }

    // Wake up on RotEnc/Remote speed changes; on GPS only if old speed was <=0
    if(tcdSpeed != oldTCDSpeed) {
        if((!(csf & (CSF_OFF|CSF_TT))) && tcdSpeed >= 0) {
            if((spdIsGPS && oldTCDSpeed <= 0) || spdIsRoR) {
                wakeup();
            }
        }
        oldTCDSpeed = tcdSpeed;
    }
    
    // "Screen saver"
    if(!(csf & CSF_OFF)) {
        if(!ssActive && (!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) && 
           ssDelay && (millis() - ssLastActivity > ssDelay)) {
            ssStart();
        }
    }

    now = millis();

    // If network is interrupted, return to stand-alone
    if(useBTTFN) {
        if( !bttfnDataNotEnabled &&
            ((lastBTTFNpacket && (now - lastBTTFNpacket > 30*1000)) ||
             (!BTTFNBootTO && !lastBTTFNpacket && (now - powerupMillis > 60*1000))) ) {
            tcdNM = false;
            tcdFPO = false;
            doorTCDFPO = true;  // Allow door sounds if not connected
            tcdSpeed = -1;
            lastBTTFNpacket = 0;
            BTTFNstartPolling = millis();
            BTTFNstopGrowInt = false;
            BTTFNBootTO = true;
            stop_seg(0); // Stop dialog segment
            pdsNow = 0;
        }
    }

    if(networkAlarm && (!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA)))) {
        networkAlarm = false;
        if(evalBool(settings.playALsnd)) {
            play_file("/alarm.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
        }
        // No special handling for CSF_OFF needed, when
        // special signal ends, it restores the old state
        emptyLED.specialSignal(DGSEQ_ALARM);
    }

    if(!(csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
        // Save volume 10 seconds after last change
        if(volchanged && (now - volchgnow > 10000)) {
            volchanged = false;
            saveCurVolume();
        }
    }

    if(pdsNow) {
        pdsNow = 0;
        if(!(csf & (CSF_OFF|CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA))) {
            ssEnd();
            if(!pdsSeg[0]) {
                stop_seg(pdsSeg[1]);
            } else {
                uint32_t f = (pdsSeg[0] & 0x0100) ? PA_LOOP : 0;
                float   vf = (float)((uint16_t)pdsSeg[0] >> 9) / 100.0f;
                pdsSeg[0] &= 0x00ff;
                play_file((const char *)pdsSeg, f|PA_SCSEGS|PA_DCSEGS|PA_DIAGVOL|PA_INTRMUS, vf);
            }
        }
    }
}

void flushDelayedSave()
{
    if(volchanged) {
        volchanged = false;
        saveCurVolume();
    }
}

/*
 * Time travel
 */

static void timeTravel(bool TCDtriggered, uint16_t P0Dur, uint16_t P1Dur)
{
    if(csf & CSF_TT)
        return;

    flushDelayedSave();

    // Cut short startup sequence if active
    if(csf & CSF_ST) {
        csf &= ~CSF_ST;
        gauges.on();
        prepareTT();
    }
    
    if(!TCDtriggered) {
        // If "empty", stand-alone TT is refused
        if(csf & CSF_EMPTY) return;
    } else {
        // If "empty" when TCD triggers TT, do a "quick refill"
        if(csf & CSF_EMPTY) {
            prepareTT();
        }
    }

    // If refill sequence is currently running, cancel it
    // and update needles immediately.
    if(csf & (CSF_REFILL|CSF_REFILLWA)) {
        csf &= ~(CSF_REFILL|CSF_REFILLWA);
        gauges.UpdateAll();
    }

    // Cancel startAlarm sequence
    csf &= ~(CSF_STARTALM|CSF_EALM);

    csf |= CSF_TT;

    // All props stop the musicplayer on TT if playTTsounds is true
    // (regardless of whether they are playing sound immediately or not)
    if(playTTsounds) {
        mp_stop();
    }

    if(!TCDtriggered && playTTsounds) {
        play_file("/travelstart.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL, TT_SOUND_FACT);
    }
        
    TTstart = TTfUpdNow = millis();
    csf |= CSF_TTP0;  // phase 0
    csf &= ~(CSF_TTP1|CSF_TTP2|CSF_EXTTT);

    // P1Dur, even if coming from TCD, is not used for timing, 
    // but only to calculate steps and for a max timeout
    if(!P1Dur) {
        P1Dur = TCDtriggered ? P1_DUR_TCD : P1_DUR;
    }
    P1_maxtimeout = P1Dur + 3000;
    
    TTStepL = TTStepC = TTStepR = 1;          // Stepping is 1
    TTFIntL = gauges.getValuePercent(0);
    if(TTFIntL < left_gauge_empty + (TTStepL * 2)) TTFIntL = 0;
    else {
        TTFIntL = P1Dur / (((TTFIntL - left_gauge_empty) / TTStepL) + 2);
    }
    TTFIntC = gauges.getValuePercent(1);
    if(TTFIntC < center_gauge_empty + (TTStepC * 2)) TTFIntC = 0;
    else {
        TTFIntC = P1Dur / (((TTFIntC - center_gauge_empty) / TTStepC) + 2);
    }
    TTFIntR = gauges.getValuePercent(2);
    if(TTFIntR < right_gauge_empty + (TTStepR * 2)) TTFIntR = 0;
    else {
        TTFIntR = P1Dur / (((TTFIntR - right_gauge_empty) / TTStepR) + 2);
    }
    
    if(TCDtriggered) {   
        // TCD-triggered TT (BTTFN, MQTT-pub, GPIO) (synced with TCD)
        csf |= CSF_EXTTT;
        P0duration = P0Dur;
        #ifdef DG_DBG
        Serial.printf("P0 duration is %d, P1 %d\n", P0duration, P1Dur);
        #endif
    } else {              
        // stand-alone
        // (EXTTT cleared above)
    }
}

static void global_timetravel()
{
    if(csf & CSF_TT) return;

    if(!bttfnTT || !bttfn_trigger_tt()) {
        timeTravel(false);
    }
}

static void prepareTT()
{
    // Clear here since this is called from two
    // places, no need to execute this twice
    doPrepareTT = false;

    // Stop dialog segment
    stop_seg(0);

    ssEnd();

    // Abort any running sequences
    csf &= ~(CSF_REFILL|CSF_REFILLWA|CSF_STARTALM|CSF_EALM);

    // Cut short startup sequence if active
    if(csf & CSF_ST) {
        csf &= ~CSF_ST;
        gauges.on();
    }

    // Stop "empty" alarm, do a quick refill

    stopEmptyAlarm();

    if( (gauges.getValuePercent(0) == left_gauge_idle) &&
        (gauges.getValuePercent(1) == center_gauge_idle) &&
        (gauges.getValuePercent(2) == right_gauge_idle) ) {
        return;     
    }
    
    gauges.setValuePercent(0, left_gauge_idle);
    gauges.setValuePercent(1, center_gauge_idle);
    gauges.setValuePercent(2, right_gauge_idle);
    gauges.UpdateAll();
    csf &= ~(CSF_EMPTY|CSF_DELAYEDALM);
}

// Wakeup: Sent by TCD upon entering dest date,
// return from tt, triggering delayed tt via ETT.
// Also called when GPS/RotEnc/Remote speed is changed
static void wakeup()
{
    // Clear here since this is called from two
    // places, no need to execute this twice
    doWakeup = false;
    
    // End screen saver
    ssEnd();
}

static void refill_plutonium()
{
    // Triggered by TCD via BTTFN/MQTT, sideswitch or autoRefill timeout.
    // Can come at any time

    if(csf & (CSF_OFF|CSF_TT))
        return;

    // Bail if already full.
    if( (gauges.getValuePercent(0) == left_gauge_idle) &&
        (gauges.getValuePercent(1) == center_gauge_idle) &&
        (gauges.getValuePercent(2) == right_gauge_idle) ) {
        return;     
    }

    // Otherwise set percentages, but do not yet Update
    gauges.setValuePercent(0, left_gauge_idle);
    gauges.setValuePercent(1, center_gauge_idle);
    gauges.setValuePercent(2, right_gauge_idle);
    csf &= ~(CSF_EMPTY|CSF_DELAYEDALM);

    // Abort any running sequences
    csf &= ~(CSF_REFILL|CSF_REFILLWA|CSF_STARTALM|CSF_EALM);

    // Start two-staged refill if currently on empty alarm
    // refillWA waits for audio to finish, and then triggers timed refill
    if(csf & CSF_EMPTYALM) {
        if(playingEmpty) csf |= CSF_REFILLWA;
        stopEmptyAlarm();
        if(csf & CSF_REFILLWA) return;
    }

    // If not currently in alarm state (or sound was stopped), do timed refill
    play_file("/refill.mp3", (ssActive ? 0 : PA_INTRMUS)|PA_ALLOWSD, 0.6f);

    // Avoid updating the needles if ss is active
    if(ssActive)
        return;

    // Trigger timed needle-update
    csf |= CSF_REFILL;
    refillNow = millis();
}

static bool set_empty()
{
    // Triggered by (user)MQTT or sideswitch
    
    // Must not run when TTrunning or !FPBUnitIsOn
    if(csf & (CSF_OFF|CSF_TT))
        return false;

    // Bail if already empty.
    if( (gauges.getValuePercent(0) == left_gauge_empty) &&
        (gauges.getValuePercent(1) == center_gauge_empty) &&
        (gauges.getValuePercent(2) == right_gauge_empty) ) {
        return false;     
    }
        
    gauges.setValuePercent(0, left_gauge_empty);
    gauges.setValuePercent(1, center_gauge_empty);
    gauges.setValuePercent(2, right_gauge_empty);

    // Avoid updating the needles if ss is active
    if(!ssActive) {
        gauges.UpdateAll();
    }
    
    // Set CSF_EMPTYALM here already for checks elsewhere
    csf |= (CSF_STARTALM|CSF_EMPTYALM|CSF_EMPTY);
    startAlarmNow = emptyNow = millis();

    csf &= ~(CSF_REFILL|CSF_REFILLWA);
    
    #ifdef HAVE_DOORSWITCH
    dsTimer = false;
    d2sTimer = false;
    #endif

    return true;
}

static void scra()
{
    int16_t segList[2];
    
    segList[0] = 1;
    segList[1] = SCASEG;
    play_file((const char *)segList, PA_SCSEGS|PA_INTRMUS);
}

static void setTTOUT(uint8_t stat)
{
    if(dsTTout) {
        digitalWrite(DOOR2_SWITCH_PIN, stat);
    }
}

static void execute_remote_command()
{
    uint32_t command = commandQueue[oCmdIdx];
    //bool pE = playingEmpty && !playingEmptyEnds;
    bool injected = false;

    // We are only called if ON
    // To check here:
    // No command execution during time travel
    // No command execution during timed sequences
    // ssActive checked by individual command

    if(!command || (csf & (CSF_TT|CSF_ST|CSF_STARTALM|CSF_REFILL|CSF_REFILLWA)))
        return;

    commandQueue[oCmdIdx] = 0;
    oCmdIdx++;
    oCmdIdx &= 0x0f;

    if(command & 0x80000000) {
        injected = true;
        command &= ~0x80000000;
        // Allow user to directly use TCD code
        if(command >= 9000 && command <= 9999) {
            command -= 9000;
        } else if(command >= 9000000 && command <= 9999999) {
            command -= 9000000;
        }
        if(!command) return;
    }

    if(command < 10) {                                // 900x
        switch(command) {
        case 1:
            play_key(1);
            break;
        case 2:
            mp_prev(mpActive);
            break;
        case 3:
            play_key(3);
            break;
        case 4:
            play_key(4);
            break;
        case 5:
            if(mpActive) {
                mp_stop();
                //if(emptyAlarm) play_empty(); // would be async
            } else {
                mp_play();
            }
            break;
        case 6:
            play_key(6);
            break;
        case 7:
            play_key(7);
            break;
        case 8:
            mp_next(mpActive);
            break;
        case 9:
            play_key(9);
            break;
        }
      
    } else if(command < 100) {                        // 90xx

        if(command == 90) {

            flushDelayedSave();
            say_ip_address();
          
        } else if(command >= 50 && command <= 59) {

            if(haveSD) {
                ssEnd();
                switchMusicFolder((uint8_t)command - 50);
                ssRestartTimer();
            }

        }
        
    } else if (command < 1000) {                      // 9xxx

        if(command >= 100 && command <= 199) {    

            ssEnd();
            command -= 100;                       // 100-199: Set "full" percentage of "Primary" gauge
            if(gauges.supportVariablePercentage(0)) {
                if(!command) command = DEF_L_GAUGE_IDLE;
                if(command > left_gauge_empty) {
                    left_gauge_idle = command;
                    if(!(csf & CSF_EMPTY)) {
                        gauges.setValuePercent(0, left_gauge_idle);
                        gauges.UpdateAll();
                    }
                }
            }
            ssRestartTimer();
          
        } else if(command >= 400 && command <= 499) {

            ssEnd();
            command -= 400;                       // 400-499: Set "full" percentage of "Power percent" gauge
            if(gauges.supportVariablePercentage(1)) {
                if(!command) command = DEF_C_GAUGE_IDLE;
                if(command > center_gauge_empty) {
                    center_gauge_idle = command;
                    if(!(csf & CSF_EMPTY)) {
                        gauges.setValuePercent(1, center_gauge_idle);
                        gauges.UpdateAll();
                    }
                }
            }
            ssRestartTimer();
          
        } else if(command >= 700 && command <= 799) {

            ssEnd();
            command -= 700;                       // 700-799: Set "full" percentage of "roentgens" gauge
            if(gauges.supportVariablePercentage(2)) {
                if(!command) command = DEF_R_GAUGE_IDLE;
                if(command > right_gauge_empty) {
                    right_gauge_idle = command;
                    if(!(csf & CSF_EMPTY)) {
                        gauges.setValuePercent(2, right_gauge_idle);
                        gauges.UpdateAll();
                    }
                }
            }
            ssRestartTimer();

        } else if(command >= 300 && command <= 399) {

            command -= 300;                       // 300-320: Set volume level
            if(command <= VOL_LEVELS - 1) {
                if(aud_state.curVolume != command) {
                    aud_state.curVolume = command;
                    volWasChanged();
                }
                play_volchg();
            }

        } else if(command >= 800 && command <= (800 + VOL_LEVELS - 1)) {

            command -= 800;                       // 800-820: Set dialog volume level
            if(dialogVol != command) {
                dialogVol = command;
                volWasChanged(false);
            }
            if(dialogVol > 0) play_dvolchg();

        } else if(command >= 501 && command <= 509) {

            play_key(command - 500);              // 501-509: Play keyX

        #ifdef DG_DBG_BL
        } else if(command >= 600 && command <= 629) {

            bi = command - 600;
        #endif

        } else {

            switch(command) {
            case 222:                             // 222/555 Disable/enable shuffle
            case 555:
                mp_makeShuffle((command == 555));
                break;
            case 888:                             // 888 go to song #0
                mp_gotonum(0, true);
                break;
            case 990:                             // 990/991: Disable/enable car mode
            case 991:
                if(!injected) {
                    bool ocm = carMode;          
                    if(command == 991) {
                        if(*settings.cm_ssid) carMode = true;
                    } else {
                        carMode = false;
                    }
                    if(ocm != carMode) {
                        saveCarMode();
                        prepareReboot();
                        delay(1000);
                        esp_restart();
                    }
                }
                break;
            }
        }

    } else if(command < 10000) {                  // 1000-9999 MQTT/DB commands

        // All below only when we're ON
        // Commands allowed while off must be handled in mqttCallback()

        if(!injected) {

            command -= 1000;
    
            switch(command) {
            case 0:
                // Trigger stand-alone Time Travel
                ssEnd();
                timeTravel(false);
                break;
            case 1:
                ssEnd();
                set_empty();
                break;
            case 2:
                ssEnd();
                refill_plutonium();
                break;
            case 5:    
                mp_play();
                break;
            case 6:
                mp_stop();
                break;
            case 7:
                mp_next(mpActive);
                break;
            case 8:
                mp_prev(mpActive);
                break;
            case 13:
                stop_key();
                break;
            case 18:
                #ifdef HAVE_MQTT
                mp_sendStatus(1);
                #endif
                break;
            case 8999:
                ssEnd();
                global_timetravel();
                break;
            }
        }

    } else {

        bool temp = true;

        switch(command) {
        case 53280:                               // 53280: Disable "update available" signal at boot
            temp = false;
            // fall through
        case 53281:                               // 53281: Enable "update available" signal at boot
            showUpdAvail = temp;
            saveUpdAvail();
            updateConfigPortalUpdValues();
            break;
        case 64738:                               // 64738: reboot
            if(!injected) {
                prepareReboot();
                delay(1000);
                esp_restart();
            }
            break;
        case 317931:                              // 317931: Unlock Gauge Type selection in Web Portal
            gaugeTypeLocked = false;
            ssRestartTimer();
            break;
        case 1000000:
            if(!injected) {
                refill_plutonium();
            }
            break;
        default:                                  // 888xxx: goto song #xxx
            if((command / 1000) == 888) {
                int num = command - 888000;
                num = mp_gotonum(num, true);
            }
            break;
        }

    }
}

static void say_ip_address()
{
    uint8_t a, b, c, d, sig;
    char ipbuf[16];
    int16_t segList[1+(3*3)+3];
    int j = 1;
    int oldVol = aud_state.curVolume;
    
    dgBusy++;
    
    bool wasActive = mp_stop(true);
    
    stopAudio();
    
    flushDelayedSave();
    
    #ifdef HAVE_MQTT
    // mp_stop(true) sends status, so no apparent need for this
    //if(!wasActive) mp_sendStatus();
    #endif

    if(!oldVol) aud_state.curVolume = DEFAULT_VOLUME;
                        
    switch(wifi_getIP(a, b, c, d)) {
    case 0:   sig = DSSEQ_WSTA; break;
    case 1:   sig = DSSEQ_WAP;  break;
    default:  sig = DSSEQ_WUNK;
    }
    emptyLED.specialSignal(sig);
    
    sprintf(ipbuf, "%d.%d.%d.%d", a, b, c, d);

    for(int i = 0; i < strlen(ipbuf); i++) {
        if(ipbuf[i] == '.')
            segList[j++] = 10;
        else 
            segList[j++] = ipbuf[i] - '0';
    }
    segList[0] = j - 1;

    play_file((const char *)segList, PA_SCSEGS);

    waitAudioDone();
    waitAudioDone();
    waitAudioDone();

    aud_state.curVolume = oldVol;
    
    dgBusy--;
    
    if(wasActive) mp_play();
    // Let audio_loop take care of updating MP status (if not playing at this point)
}

static bool switchMusicFolder(uint8_t nmf, bool isSetup)
{
    bool waitShown = false;

    if(nmf > 9) return false;

    if((musFolderNum != nmf) || isSetup) {
        uint8_t tempperc = 0;

        dgBusy++;
        
        if(!isSetup) {
            musFolderNum = nmf;
            // Initializing the MP can take a while;
            // need to stop all audio before calling
            // mp_init()
            mp_stop(true);
            stopAudio();
        }
        if(haveSD) {
            if(mp_checkForFolder(musFolderNum) == -1) {
                if(!isSetup) flushDelayedSave();
                showWaitSequence();
                waitShown = true;
                play_file("/renaming.mp3", PA_INTRMUS|PA_ALLOWSD);
                waitAudioDone();
            }
        }
        if(!isSetup) {
            saveMusFoldNum();
        }
        if(mprengauge >= 0) {
            tempperc = isSetup ? 0 : gauges.getValuePercent(mprengauge);
        }
        mprengaugetouched = false;
        mp_init(isSetup);
        if(mprengaugetouched && mprengauge >= 0) {
            gauges.setValuePercent(mprengauge, tempperc);
            gauges.UpdateAll();
        }
        if(waitShown) {
            endWaitSequence();
        }

        dgBusy--;

        // Let audio_loop take care of updating MP status
    }

    return waitShown;
} 

void showMPRPrecDone(unsigned int perc)
{
    if(mprengauge < 0)
        return;

    gauges.setValuePercent(mprengauge, perc);
    gauges.UpdateAll();
    mprengaugetouched = true;
}

/*
 * Helpers
 */

static bool checkGauges(bool doAlarm)
{
    if( (gauges.getValuePercent(0) == left_gauge_empty) ||
        (gauges.getValuePercent(1) == center_gauge_empty) ||
        (gauges.getValuePercent(2) == right_gauge_empty) ) {

        gauges.setValuePercent(0, left_gauge_empty);
        gauges.setValuePercent(1, center_gauge_empty);
        gauges.setValuePercent(2, right_gauge_empty);
        gauges.UpdateAll();

        csf |= CSF_EMPTY;
        emptyNow = millis();
        if(doAlarm) {
            startEmptyAlarm();
        } else if(TTalarmDelay) {
            csf |= CSF_DELAYEDALM;
        }
        
        return false;
    }

    return true;
}

static void startEmptyAlarm()
{
    play_empty();
    #ifdef DG_DBG_BL
    emptyLED.startBlink(EMPTY_INTERVAL, bi);
    #else
    emptyLED.startBlink(EMPTY_INTERVAL, 10);
    #endif
    emptyAlarmNow = millis();
    csf |= CSF_EMPTYALM;

    // cancel timed sequence
    csf &= ~(CSF_STARTALM|CSF_EALM|CSF_DELAYEDALM);  
}

static void stopEmptyAlarm()
{
    if(playingEmpty) stopAudioAtLoopEnd();
    remove_appended_empty();
    emptyLED.stopBlink();

    // cancel startAlarm or other alarm-related timed sequences
    csf &= ~(CSF_EMPTYALM|CSF_STARTALM|CSF_EALM|CSF_DELAYEDALM);  
}

static void gauge_lights_on()
{
    digitalWrite(BACKLIGHTS_PIN, HIGH);
}

static void gauge_lights_off()
{
    digitalWrite(BACKLIGHTS_PIN, LOW);
}

/* Keys & buttons */

static void sideSwitch_scan()
{
    sideSwitch.scan();
}

static void sideSwitchLongPress()
{
    isSSwitchPressed = true;
    isSSwitchChange = true;
}

static void sideSwitchLongPressStop()
{
    isSSwitchPressed = false;
    isSSwitchChange = true;
}

#ifdef HAVE_DOORSWITCH
static void play_door_snd(int doorNum, bool isOpen)
{
    // Sounds for same door may interrupt themselves; if sound for
    // other door is to be played while first door's is running, we 
    // only interrupt if reasonable part of the first door's sound
    // is already played back.
    unsigned long now = millis();
    if((lastDoorNum == doorNum) || !lastDoorNum || (now - lastDoorSoundNow > 750)) {
        if(playingDoor || checkAudioDone()) {
            play_file(isOpen ? "/dooropen.mp3" : "/doorclose.mp3", PA_ALLOWSD|PA_DOOR);
            lastDoorSoundNow = now;
            lastDoorNum = doorNum;
        }
    }
}

bool check_only_when_tcd_off()
{
    // Checks "Only if TCD is fake-off" and actual TCD status
    return (!dsPlayO || doorTCDFPO);
}

static void dsScan()
{
    // Use this after init
    if(dsPlay) doorSwitch_scan();
}
static void doorSwitch_scan()
{
    // Don't use after init
    doorSwitch.scan();
    if(!dsTTout) door2Switch.scan();
}
static void doorSwitchLongPress()
{
    isDSwitchPressed = true;
    isDSwitchChange = true;
    isDSwitchChangeNow = millis();
}
static void doorSwitchLongPressStop()
{
    isDSwitchPressed = false;
    isDSwitchChange = true;
    isDSwitchChangeNow = millis();
}
static void door2SwitchLongPress()
{
    isD2SwitchPressed = true;
    isD2SwitchChange = true;
    isD2SwitchChangeNow = millis();
}
static void door2SwitchLongPressStop()
{
    isD2SwitchPressed = false;
    isD2SwitchChange = true;
    isD2SwitchChangeNow = millis();
}
#endif

static void ttkeyScan()
{
    TTKey.scan();
    sideSwitch_scan();
}

static void Button1Scan()
{
    Button1.scan();
}

static void TTKeyPressed()
{
    ttBS |= DG_BPRESSED;
}

static void TTKeyHeldStart()
{
    ttBS |= DG_BHELDS;
}

static void TTKeyHeldEnd()
{
    ttBS |= DG_BHELDE;
}

static void TTKeyEHeldStart()
{
    ttBS &= ~DG_BHELDS;
    ttBS |= DG_BEHELDS;
}

static void TTKeyEHeldEnd()
{
    ttBS |= DG_BEHELDE;
}

static void Button1Pressed()
{
    b1BS |= DG_BPRESSED;
}

static void Button1HeldStart()
{
    b1BS |= DG_BHELDS;
}

static void Button1HeldEnd()
{
    b1BS |= DG_BHELDE;
}

static void Button1EHeldStart()
{
    b1BS &= ~DG_BHELDS;
    b1BS |= DG_BEHELDS;
}

static void Button1EHeldEnd()
{
    b1BS |= DG_BEHELDE;
}

/* 
 *  "Screen saver"
 *  
 *  - switches off backlight 
 *  - set gauges to zero
 *  - stops empty alarm sound (but not alarm itself)
 *  
 */

static void ssStart()
{
    if(ssActive)
        return;

    // Stop empty alarm sound
    if((csf & CSF_EMPTYALM) && playingEmpty) {
        stopAudioAtLoopEnd();
    }

    gauge_lights_off();
    gauges.off();

    ssActive = true;
}

static void ssRestartTimer()
{
    ssLastActivity = millis();
}

static void ssEnd()
{
    if(csf & CSF_OFF)
        return;

    ssRestartTimer();

    if(!ssActive)
        return;

    gauge_lights_on();
    gauges.on();

    //if(emptyAlarm && !mpActive) play_empty(); // would be async

    ssActive = false;
}

/*
 * Show special signals
 */

void showWaitSequence()
{
    emptyLED.specialSignal(DGSEQ_WAIT);
}

void endWaitSequence()
{
    emptyLED.specialSignal(0);
}

void showCopyError()
{
    emptyLED.specialSignal(DGSEQ_ERRCOPY);
}

void gaugesCompleteOff()
{
    gauge_lights_off();
    gauges.off();
}

void allOff()
{
    gaugesCompleteOff();
    emptyLED.stopBlink();
    emptyLED.specialSignal(0);
}

void prepareReboot()
{
    dgBusy = 1;
    mp_stop(true);
    stopAudio();
    wifiMDNSGoodBye();
    allOff();
    setTTOUT(LOW);
    flushDelayedSave();
    delay(500);
    unmount_fs();
    delay(100);
}

/*
 * Others
 */

void volWasChanged(bool actualVol)
{
    volchanged = true;
    volchgnow = millis();
    storeCurVolume();
    updateConfigPortalVolValues();
    #ifdef HAVE_MQTT
    if(actualVol) mp_sendStatus();
    #endif
}

void play_volchg()
{
    if(playingEmpty)
        return;
    if(mpActive)
        return;
    if(!audioFreeExpVolChg())
        return;
    play_file("/volchg.mp3", PA_VOLCHG|PA_ALLOWSD);
}

static void play_dvolchg()
{
    const int16_t segs[2] = { 1, 30 };

    mp_stop(true);
    stopAudio();
                
    play_file((const char *)segs, PA_SCSEGS|PA_DCSEGS|PA_DIAGVOL|PA_VOLCHG);
}

static void waitAudioDone()
{
    int timeout = 400;

    while(!checkAudioDone() && timeout--) {
        mydelay(10);
    }
}

/*
 *  Do this whenever we are caught in a while() loop
 *  This allows other stuff to proceed
 */
static void myloop()
{
    wifi_loop();
    audio_loop();
    #ifdef HAVE_DOORSWITCH
    dsScan();
    #endif
    bttfn_loop_quick();
}

/*
 * MyDelay:
 * Calls myloop() periodically
 */
void mydelay(unsigned long mydel)
{
    unsigned long startNow = millis();
    myloop();
    while(millis() - startNow < mydel) {
        delay(10);
        myloop();
    }
}

unsigned long millisNonZero()
{
    unsigned long now = millis();
    if(!now) now--;
    return now;
}

static uint8_t restrict_gauge_idle(int val, int minimum, int maximum, uint8_t def)
{
    if(val <= minimum) return def;
    if(val > maximum)  return 100;
    return val;
}

static uint8_t restrict_gauge_empty(int val, int minimum, int maximum, uint8_t def)
{
    if(val < minimum)  return 0;
    if(val >= maximum) return def;
    return val;
}

/*
 * Basic Telematics Transmission Framework (BTTFN)
 */

static bool check_packet(uint8_t *buf)
{
    // Basic validity check
    if(memcmp(buf, BTTFUDPHD, 4))
        return false;

    uint8_t a = 0;
    for(int i = 4; i < BTTF_PACKET_SIZE - 1; i++) {
        a += buf[i] ^ 0x55;
    }

    return (buf[BTTF_PACKET_SIZE - 1] == a);
}

bool addCmdQueue(uint32_t command)
{
    if(!command) return false;

    if(commandQueue[iCmdIdx])
        return false;

    commandQueue[iCmdIdx] = command;
    iCmdIdx++;
    iCmdIdx &= 0x0f;

    return true;
}

static void bttfn_eval_response(uint8_t *buf, bool checkCaps)
{
    if(checkCaps && (buf[5] & 0x40)) {
        bttfnReqStatus &= ~0x40;     // Do no longer poll capabilities
        if(buf[31] & 0x01) {
            bttfnReqStatus &= ~0x02; // Do no longer poll speed, comes over multicast
        }
        if(buf[31] & 0x10) {
            TCDSupportsNOTData = true;
            TCDSupportsSSID = !!(buf[31] & 0x40);
        }
        TCDSupportsCMDDOOR = !!(buf[31] & 0x20);
    }
    
    if(buf[5] & 0x02) {
        tcdSpeed = (int16_t)(buf[18] | (buf[19] << 8));
        if(tcdSpeed > 88) tcdSpeed = 88;
        if(!(spdIsRoR = !!(buf[26] & (0x80|0x20)))) {    // Speed is from RotEnc or Remote
            if((buf[31] & 0x80) && (buf[32] & 0x02)) {
                spdIsGPS = !!(buf[34] & 0x01);
            } else {
                spdIsGPS = true;
            }
        } else {
            spdIsGPS = false;
        }
    }

    if(buf[5] & 0x10) {
        tcdNM  = !!(buf[26] & 0x01);
        tcdFPO = doorTCDFPO = !!(buf[26] & 0x02);   // 1 means fake power off
        tcdIsBusy = !!(buf[26] & 0x10);
    } else {
        tcdNM = false;
        tcdFPO = false;
        doorTCDFPO = true;  // Allow door sounds in this unlikely case
    }

    if(!bttfnHaveTCDSSID && !checkCaps && TCDSupportsSSID) {
        bttfnHaveTCDSSID = 1;
        memcpy((void *)TCDSSID, (void *)&buf[41], 6);
        TCDSSID[6] = buf[18];
        TCDpwMarker = buf[19] & 0x01;
    }
}

static void handle_tcd_notification(uint8_t *buf)
{
    uint32_t seqCnt;

    // Note: This might be called while we are in a
    // wait-delay-loop. Best to just set flags here
    // that are evaluated synchronously (=later).
    // Do not stuff that messes with display, input,
    // etc.

    if(buf[5] & BTTFN_NOT_DATA) {
        if(TCDSupportsNOTData) {
            bttfnDataNotEnabled = true;
            bttfnLastNotData = millis();
            seqCnt = GET32(buf, 27);
            if(bttfnSessionID && (bttfnSessionID != seqCnt)) {
                lastBTTFNKA = bttfnLastNotData - BTTFN_KA_INTERVAL + (BTTFN_KA_OFFSET*1000);
                bttfnTCDDataSeqCnt = 1;
                bttfnHaveTCDSSID = 0;
            }
            bttfnSessionID = seqCnt;
            seqCnt = GET32(buf, 6);
            if(seqCnt > bttfnTCDDataSeqCnt || seqCnt == 1) {
                #ifdef DG_DBG_NET
                Serial.println("Valid NOT_DATA packet received");
                #endif
                bttfn_eval_response(buf, false);
            } else {
                #ifdef DG_DBG_NET
                Serial.printf("Out-of-sequence NOT_DATA packet received %d %d\n", seqCnt, bttfnTCDDataSeqCnt);
                #endif
            }
            bttfnTCDDataSeqCnt = seqCnt;
        }
        return;
    }
    
    switch(buf[5]) {
    case BTTFN_NOT_SPD:
        seqCnt = GET32(buf, 12);
        if(seqCnt > bttfnTCDSeqCnt || seqCnt == 1) {
            spdIsGPS = spdIsRoR =  false;
            switch(buf[8] | (buf[9] << 8)) {
            case BTTFN_SSRC_GPS:
                spdIsGPS = true;
                break;
            case BTTFN_SSRC_ROTENC:
            case BTTFN_SSRC_REM:
                spdIsRoR = true;
                break;
            case BTTFN_SSRC_P1:
                // If packets come out-of-order, we might
                // get this one before TTrunning, and we
                // don't want a switch to usingGPSS only 
                // because of P1 speed
                if(!(csf & CSF_TT)) return;
                // fall through
            default:
                break;
            }
            tcdSpeed = (int16_t)(buf[6] | (buf[7] << 8));
            if(tcdSpeed > 88) tcdSpeed = 88;
        } else {
            #ifdef DG_DBG_NET
            Serial.printf("Out-of-sequence packet received from TCD %d %d\n", seqCnt, bttfnTCDSeqCnt);
            #endif
        }
        bttfnTCDSeqCnt = seqCnt;
        break;
    case BTTFN_NOT_PREPARE:
        // Prepare for TT. Comes at some undefined point,
        // an undefined time before the actual tt, and
        // may not come at all.
        // We disable our Screen Saver and do a "REFILL"
        // if empty.
        // We don't ignore this if TCD is connected by wire,
        // because this signal does not come via wire.
        doPrepareTT = true;
        break;
    case BTTFN_NOT_TT:
        // Trigger Time Travel (if not running already)
        // Ignore command if TCD is connected by wire
        if(!TCDbyWire && (!(csf & CSF_TT)) && !dgBusy) {
            networkTimeTravel = true;
            networkReentry = networkAbort = false;
            networkLead = buf[6] | (buf[7] << 8);
            networkP1 = buf[8] | (buf[9] << 8);
            #ifdef DG_PROFILER
            debugOutput("NOT_TT accepted\n");
            #endif
        #ifdef DG_PROFILER
        } else {
            debugOutput("NOT_TT ignored. TCD conn %d  CSF_TT %x  busy %d\n", TCDbyWire, csf & CSF_TT, dgBusy);
        #endif
        }
        break;
    case BTTFN_NOT_REENTRY:
        // Start re-entry (if TT currently running)
        // Ignore command if TCD is connected by wire
        if(!TCDbyWire) {
            if(csf & CSF_TT) networkReentry = true;
            else networkTimeTravel = false;
        }
        break;
    case BTTFN_NOT_ABORT_TT:
        // Abort TT (if TT currently running or triggered)
        // Ignore command if TCD is connected by wire
        if(!TCDbyWire && ((csf & CSF_TT) || networkTimeTravel)) {
            networkAbort = true;
            #ifdef DG_PROFILER
            debugOutput("NOT_ABORT_TT accepted\n");
            #endif
        #ifdef DG_PROFILER
        } else {
            debugOutput("NOT_ABORT_TT ignored. %d %d %d\n", TCDbyWire, csf & CSF_TT, networkTimeTravel);
        #endif
        }
        break;
    case BTTFN_NOT_ALARM:
        networkAlarm = true;
        break;
    case BTTFN_NOT_REFILL:
        if(!dgBusy) {
            addCmdQueue(1000000);
        }
        break;
    case BTTFN_NOT_PCG_CMD:
        if(!dgBusy) {
            addCmdQueue(GET32(buf, 6));
        }
        break;
    case BTTFN_NOT_WAKEUP:
        doWakeup = true;
        break;
    case BTTFN_NOT_INFO:
        {
            uint16_t tcdi1 = buf[6] | (buf[7] << 8);
            uint16_t tcdi2 = buf[8] | (buf[9] << 8);
            if(tcdi1 & BTTFN_TCDI1_EXT) {
                tcdNM  = !!(tcdi1 & BTTFN_TCDI1_NM);
                tcdFPO = !!(tcdi1 & BTTFN_TCDI1_OFF);
            }
            tcdIsBusy = !!(tcdi2 & BTTFN_TCDI2_BUSY);
        }
        break;
    case BTTFN_NOT_PDS:
        pdsNow = millisNonZero();
        pdsSeg[0] = (int16_t)((buf[7] << 8) | buf[6]);
        pdsSeg[1] = (int16_t)((buf[9] << 8) | buf[8]);
        pdsSeg[2] = (int16_t)((buf[11] << 8) | buf[10]);
        break;
    }
}

// Check for pending MC packet and parse it
static bool bttfn_checkmc()
{
    int psize = dgMcUDP->parsePacket();

    if(!psize)
        return false;

    // This returns true as long as a packet was received
    // regardless whether it was for us or not. Point is
    // to clear the receive buffer.
    
    dgMcUDP->read(BTTFMCBuf, BTTF_PACKET_SIZE);

    #ifdef DG_DBG_NET
    Serial.printf("Received multicast packet from %s\n", dgMcUDP->remoteIP().toString());
    #endif

    if(haveTCDIP) {
        if(bttfnTcdIP != dgMcUDP->remoteIP())
            return true;
    } else {
        // Do not use tcdHostNameHash; let DISCOVER do its work
        // and wait for a result.
        return true;
    }

    if(!check_packet(BTTFMCBuf))
        return true;

    if((BTTFMCBuf[4] & 0x4f) == (BTTFN_VERSION | 0x40)) {

        // A notification from the TCD
        handle_tcd_notification(BTTFMCBuf);
    
    }

    return true;
}

// Check for pending packet and parse it
static void BTTFNCheckPacket()
{
    unsigned long mymillis = millisNonZero();
    
    int psize = dgUDP->parsePacket();
    if(!psize) {
        if(!bttfnDataNotEnabled && BTTFNPacketDue) {
            if((mymillis - BTTFNTSRQAge) > BTTFN_RESPONSE_TO) {
                // Packet timed out
                BTTFNPacketDue = false;
                // Immediately trigger new request for
                // the first 10 timeouts, after that
                // the new request is only triggered
                // in greater intervals via bttfn_loop().
                if(haveTCDIP && BTTFNfailCount < 10) {
                    BTTFNfailCount++;
                    BTTFNUpdateNow = 0;
                }
            }
        }
        return;
    }
    
    dgUDP->read(BTTFUDPBuf, BTTF_PACKET_SIZE);

    if(!check_packet(BTTFUDPBuf))
        return;

    if((BTTFUDPBuf[4] & 0x4f) == (BTTFN_VERSION | 0x40)) {

        // A notification from the TCD
        handle_tcd_notification(BTTFUDPBuf);

    } else {

        // (Possibly) a response packet
    
        if(GET32(BTTFUDPBuf, 6) != BTTFUDPID)
            return;
    
        // Response marker missing or wrong version, bail
        if((BTTFUDPBuf[4] & 0x8f) != (BTTFN_VERSION | 0x80))
            return;

        BTTFNfailCount = 0;
    
        // If it's our expected packet, no other is due for now
        BTTFNPacketDue = false;

        if(BTTFUDPBuf[5] & 0x80) {
            if(!haveTCDIP) {
                bttfnTcdIP = dgUDP->remoteIP();
                haveTCDIP = true;
                #ifdef DG_DBG_NET
                Serial.printf("Discovered TCD IP %d.%d.%d.%d\n", bttfnTcdIP[0], bttfnTcdIP[1], bttfnTcdIP[2], bttfnTcdIP[3]);
                #endif
            } else {
                #ifdef DG_DBG_NET
                Serial.println("Internal error - received unexpected DISCOVER response");
                #endif
            }
        }

        // TCD did register us, so use current millis as
        // baseline for KEEP_ALIVE (lastBTTFNKA)
        lastBTTFNpacket = lastBTTFNKA = mymillis;

        bttfn_eval_response(BTTFUDPBuf, true);
    }
}

static void BTTFNPreparePacketTemplate()
{
    memset(BTTFUDPTBuf, 0, BTTF_PACKET_SIZE);

    // ID
    memcpy(BTTFUDPTBuf, BTTFUDPHD, 4);

    // Tell the TCD about our hostname
    // 13 bytes total. If hostname is longer, last in buf is '.'
    memcpy(BTTFUDPTBuf + 10, settings.hostName, 13);
    if(strlen(settings.hostName) > 13) BTTFUDPTBuf[10+12] = '.';

    BTTFUDPTBuf[10+13] = BTTFN_TYPE_PCG;

    // Version, MC-marker, ND-marker, DC-marker
    BTTFUDPTBuf[4] = BTTFN_VERSION | BTTFN_SUP_MC | BTTFN_SUP_ND | BTTFN_SUP_DB;
    BTTFUDPTBuf[39] = checkDC();
}

static void BTTFNPreparePacket()
{
    memcpy(BTTFUDPBuf, BTTFUDPTBuf, BTTF_PACKET_SIZE);
} 

static void BTTFNDispatch()
{
    uint8_t a = 0;
    for(int i = 4; i < BTTF_PACKET_SIZE - 1; i++) {
        a += BTTFUDPBuf[i] ^ 0x55;
    }
    BTTFUDPBuf[BTTF_PACKET_SIZE - 1] = a;

    if(haveTCDIP) {
        dgUDP->beginPacket(bttfnTcdIP, BTTF_DEFAULT_LOCAL_PORT);
    } else {
        #ifdef DG_DBG_NET
        Serial.printf("Sending multicast (hostname hash %x)\n", tcdHostNameHash);
        #endif
        dgUDP->beginPacket(bttfnMcIP, BTTF_DEFAULT_LOCAL_PORT + 1);
    }
    dgUDP->write(BTTFUDPBuf, BTTF_PACKET_SIZE);
    dgUDP->endPacket();
}

// Send a new data request
static bool BTTFNSendRequest()
{
    BTTFNPacketDue = false;

    BTTFNUpdateNow = millisNonZero();

    if(WiFi.status() != WL_CONNECTED) {
        BTTFNWiFiUp = false;
        return false;
    }

    BTTFNWiFiUp = true;

    // Send new packet
    BTTFNPreparePacket();

    // Serial
    BTTFUDPID = (uint32_t)millis();
    SET32(BTTFUDPBuf, 6, BTTFUDPID);

    // Request status and speed
    BTTFUDPBuf[5] = bttfnReqStatus;

    if(!haveTCDIP) {
        BTTFUDPBuf[5] |= 0x80;
        SET32(BTTFUDPBuf, 31, tcdHostNameHash);
    }

    BTTFNDispatch();

    BTTFNTSRQAge = millis();
    
    BTTFNPacketDue = true;
    
    return true;
}

static unsigned long BTTFNCalcPollInterval()
{
    if(!lastBTTFNpacket) {
        // We never received anything. Grow polling interval
        if(!BTTFNstopGrowInt) {
            unsigned long pollingTime = millis() - BTTFNstartPolling;
            if(pollingTime < 5*60*1000) {
                return BTTFN_POLL_INT;
            } else if(pollingTime < 10*60*1000) {
                return BTTFN_POLL_INT * 3;
            } else if(pollingTime < 30*60*1000) {
                return BTTFN_POLL_INT * 6;
            }
            BTTFNstopGrowInt = true;
        }
        return BTTFN_POLL_INT * 30;
    }

    return BTTFN_POLL_INT;
}

static bool bttfn_connected()
{
    if(!useBTTFN)
        return false;

    if(!haveTCDIP)
        return false;
    
    if(WiFi.status() != WL_CONNECTED)
        return false;

    if(!lastBTTFNpacket)
        return false;

    return true;
}

static bool bttfn_trigger_tt()
{
    if(!bttfn_connected())
        return false;

    if((csf & CSF_TT) || tcdIsBusy)
        return false;

    BTTFNPreparePacket();

    // Trigger BTTFN-wide TT
    BTTFUDPBuf[5] = 0x80;           

    BTTFNDispatch();

    return true;
}

static bool bttfn_send_command(uint8_t cmd, uint8_t p1, uint8_t p2)
{
    if(!bttfn_connected())
        return false;

    BTTFNPreparePacket();
    
    //BTTFUDPBuf[5] = 0x00; // 0 already

    SET32(BTTFUDPBuf, 6, bttfnSeqCnt);         // Seq counter
    bttfnSeqCnt++;
    if(!bttfnSeqCnt) bttfnSeqCnt++;

    BTTFUDPBuf[25] = cmd;                      // Cmd + parms
    BTTFUDPBuf[26] = p1;
    BTTFUDPBuf[27] = p2;

    BTTFNDispatch();

    #ifdef DG_DBG_NET
    Serial.printf("Sent command %d\n", cmd);
    #endif

    BTTFNLastCmdSent = millisNonZero();

    return true;
}

#ifdef HAVE_DOORSWITCH
static bool bttfn_send_door(bool doorOpen, int doorNum, unsigned long del)
{
    if(!TCDSupportsCMDDOOR || !doorTCD || tcdIsBusy || (dsPlayTCDO && !tcdFPO))
        return false;

    // If TCD-controlled TT active, don't bother the TCD with door sounds
    if(csf & CSF_EXTTT)
        return false;

    if(!doorTCDS) doorNum = 0;

    uint8_t p1 = (del >> 8) & 0x1f;
    if(!doorOpen) p1 |= 0x80;
    p1 |= (doorNum & 0x03) << 5;

    bttfn_send_command(BTTFN_REMCMD_DOOR, p1, del & 0xff);

    #ifdef DG_DBG_NET
    Serial.println("Door sound triggered");
    #endif

    return true;
}
#endif

static void bttfn_setup()
{
    useBTTFN = false;

    // string empty? Disable BTTFN.
    if(!settings.tcdIP[0])
        return;

    haveTCDIP = isIp(settings.tcdIP);
    
    if(!haveTCDIP) {
        tcdHostNameHash = 0;
        unsigned char *s = (unsigned char *)settings.tcdIP;
        for ( ; *s; ++s) tcdHostNameHash = 37 * tcdHostNameHash + tolower(*s);
    } else {
        bttfnTcdIP.fromString(settings.tcdIP);
    }
    
    dgUDP = &bttfUDP;
    dgUDP->begin(BTTF_DEFAULT_LOCAL_PORT);

    dgMcUDP = &bttfMcUDP;
    dgMcUDP->beginMulticast(bttfnMcIP, BTTF_DEFAULT_LOCAL_PORT + 2);
    
    BTTFNPreparePacketTemplate();
    
    BTTFNfailCount = 0;
    useBTTFN = true;
}

void bttfn_loop()
{
    if(!useBTTFN)
        return;

    int t = 100;

    while(bttfn_checkmc() && t--) {}

    unsigned long now = millisNonZero();
            
    BTTFNCheckPacket();
    
    if(bttfnDataNotEnabled) {
        if(now - lastBTTFNKA > BTTFN_KA_INTERVAL) {
            if(!BTTFNLastCmdSent || (now - BTTFNLastCmdSent > (BTTFN_KA_INTERVAL/2))) {
                bttfn_send_command(BTTFN_REMCMD_KEEPALIVE, 0, 0);
            }
            BTTFNLastCmdSent = 0;
            do {
                lastBTTFNKA += BTTFN_KA_INTERVAL;
            } while(now - lastBTTFNKA >= BTTFN_KA_INTERVAL);
        }
        if(now - bttfnLastNotData > BTTFN_DATA_TO) {
            // Return to polling if no NOT_DATA for too long
            bttfnDataNotEnabled = false;
            bttfnTCDDataSeqCnt = 1;
            // Re-do DISCOVER, TCD might have got new IP address
            if(tcdHostNameHash) haveTCDIP = false;
            // Don't assume TCD comes back with same SSID/pwMarker
            bttfnHaveTCDSSID = 0;
            // Avoid immediate return to stand-alone in main_loop()
            lastBTTFNpacket = now;
            #ifdef DG_DBG_NET
            Serial.println("NOT_DATA timeout, returning to polling");
            #endif
        }
    } else if(!BTTFNPacketDue) {
        // If WiFi status changed, trigger immediately
        if(!BTTFNWiFiUp && (WiFi.status() == WL_CONNECTED)) {
            BTTFNUpdateNow = 0;
        }
        if((!BTTFNUpdateNow) || (millis() - BTTFNUpdateNow > BTTFNCalcPollInterval())) {
            BTTFNSendRequest();
        }
    }
}

static void bttfn_loop_quick()
{
    if(!useBTTFN)
        return;
    
    int t = 100;
    
    while(bttfn_checkmc() && t--) {}
}
