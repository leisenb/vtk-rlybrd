#ifndef __CONSTANTS
#define __CONSTANTS

#define GPIO0 23
#define GPIO1 24
#define GPIO2 25
#define GPIO3 26

#define SWSER_RX 8
#define SWSER_TX 9
#define SWSER_ACT 10

#define VSENSE 19
#define DMX_LED 3
#define SET_MAX 2
#define TEMPSENS 5
#define RLY2 6
#define RLY1 7


#define LONG_BLINK_TIME 1500
#define SHORT_BLINK_TIME 250
#define CYCLE_TIME 50 //Milliseconds

typedef enum {
    STATE_INIT, //0
    STATE_DMX_OK, //1
    STATE_DMX_NOK_1, //2
    STATE_DMX_NOK_2, //3
    STATE_DMX_IDENTIFY_1, //4
    STATE_DMX_IDENTIFY_2, //5
  } State;
  
  typedef struct {
    State currentState;
    State nextState;
    bool stateChanged;
    unsigned long stateStartTime;
  } FSM;

#define TEMPERATURE_PRECISION 9

#define DMX_ERR_TIMEOUT 2500

#define DMX_MFR_ID 0x09A1H 
#define MFR_LABEL "Veranstaltungstechnik Koenig"
#define DEV_LABEL "DMX RDM 2CH RELAY V2.1"
#define DEV_MDL_ID 1
#define DEF_RDM_PERS 1

#define PERS_NAME_1 "2CH-SW   "
#define PERS_FOOT_1 1
#define PERS_NAME_2 "1CH-XO   "
#define PERS_FOOT_2 1
#define PERS_NAME_3 "1CH-XO-IH"
#define PERS_FOOT_3 1
#define PERS_NAME_4 "1CH-XO-IL"
#define PERS_FOOT_4 1


const uint16_t my_pids[] = {
  E120_DEVICE_HOURS
};
const RDMSENSOR sensors[] = {
  {E120_SENS_VOLTAGE, E120_UNITS_VOLTS_DC, E120_PREFIX_NONE, 0, 32, 20, 28, false, true, "Voltage VCC"},
  {E120_SENS_TEMPERATURE, E120_UNITS_CENTIGRADE, E120_PREFIX_NONE, 0, 80, 5, 55, false, true, "Temp Sens 1"},
  {E120_SENS_TEMPERATURE, E120_UNITS_CENTIGRADE, E120_PREFIX_NONE, 0, 80, 5, 55, false, true, "Temp Sens 2"} 
};
const RDMPERSONALITY my_personalities[] = {
  // Footprint (number of channels) and name
  {PERS_FOOT_1, PERS_NAME_1},
  {PERS_FOOT_2, PERS_NAME_2},
  {PERS_FOOT_3, PERS_NAME_3},
  {PERS_FOOT_4, PERS_NAME_4},
};

struct RDMINIT rdmInit = {
  MFR_LABEL, // Manufacturer Label
  DEV_MDL_ID, // Device Model ID
  DEV_LABEL, // Device Model Label
  DEF_RDM_PERS, // Default RDM Personality
  (sizeof(my_personalities)/sizeof(RDMPERSONALITY)), my_personalities,  
  (sizeof(my_pids)/sizeof(uint16_t)), my_pids,
  (sizeof(sensors)/sizeof(RDMSENSOR)), sensors
};

#endif