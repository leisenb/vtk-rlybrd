#include <SoftwareSerial.h>
#include <OneWire.h>
#include <DallasTemperature.h>

//README: Ich verstehe nicht, was passiert. Das Board verhält sich, wie es soll, aber sobald DMX mit aktivem RDM angesteckt wird (an meinem Lightcomamnder funktioniert es soweit), scheint der Prozessor zu crashen und es passieren wilde Dinge, die LEDs flackern, die Relais klackern, und ich verstehe es nicht. Würde das Problem gerne in Hardware erschlagen, das kann ich wenigstens ... ._.
//README2: Ich bin kein guter Programmierer. Ich bin froh, wenn jemand der das besser kann, als ich, sich darum ordentlich kümmert.



#include "DMXSerial2.h"
#include "constants.h"


struct SensorValues {
  double TempSens1Min;
  double TempSens1Curr;
  double TempSens1Max;
  double TempSens2Min;
  double TempSens2Curr;
  double TempSens2Max;
  double SupplyVoltageMin;
  double SupplyVoltageCurr;
  double SupplyVoltageMax;
  int8_t debugSerial;
  int8_t GPIO1_VALUE;
};

struct DMXParams {
  int16_t address = 1;
  int8_t personality = 1;
  int8_t value1 = 0;
  int8_t value2 = 0;
  int8_t isIdentifying = 0;
  unsigned long noPacketSince = 0;
  unsigned long deviceHours = 0;
};


void initPins();
void initTempSensors();
void initSensorValues();
void sensorUpdate();
void initSoftwareSerial();
void initDMX();
void pollDMX();
void updateDeviceHours();


SoftwareSerial dbgSerial(SWSER_RX, SWSER_TX);
OneWire oneWire(TEMPSENS);
DallasTemperature tSensors(&oneWire);
DeviceAddress tSens1, tSens2;

//FUNCTION PROTOTYPES
bool8 processCommand(struct RDMDATA *rdm, uint16_t *nackReason);
bool8 getSensorValue(uint8_t sensorNr, int16_t *value, int16_t *lowestValue, int16_t *highestValue, int16_t *recordedValue);

FSM dmxFSM;

void dmxFSMEnter(State state);
void dmxFSMDo(State state);
void dmxFSMExit(State state);
State dmxFSMTransition(State current);

unsigned long lastDMXFSMUpdate = 0;
int8_t extTemp = 1;
struct SensorValues sensorValues;
struct DMXParams dmxParams;



void setup() {
  
  initPins();
  initSoftwareSerial();
  initTempSensors();
  initSensorValues();
  sensorUpdate();
  initDMX();
  dmxFSM.currentState = STATE_INIT;
  dmxFSM.nextState = STATE_INIT;
  dmxFSM.stateChanged = true;
  dmxFSM.stateStartTime = millis();
  dmxFSMEnter(dmxFSM.currentState);
  if(!sensorValues.debugSerial) {
    dbgSerial.print("Current State: ");
    dbgSerial.println(dmxFSM.currentState);
  } 
}

void loop() {
    dbgSerial.print("Current State: ");
    dbgSerial.println(dmxFSM.currentState);
  sensorUpdate();
  pollDMX();
  updateDeviceHours(); 
  unsigned long now = millis();
  if (now - lastDMXFSMUpdate >= CYCLE_TIME) { //prüfe, ob seit letztem FSM Update eine ganze Zykluszeit vergangen ist
    lastDMXFSMUpdate = now; //falls ja, ist jetzt das letzte update
  }
  if (dmxFSM.currentState != dmxFSM.nextState) { //wenn der aktuelle State nicht der State für den nächsten Durchlauf ist:
    dmxFSMExit(dmxFSM.currentState); //mache die Exit Anweisungen des jetzigen States
    dmxFSM.currentState = dmxFSM.nextState; //setze den neuen State als aktuellen State
    dmxFSM.stateChanged = true; //setze das Änderungsflag, damit Enter nur 1x läuft
    dmxFSM.stateStartTime = now; //setze State Start Zeit für zeitbasierte Switches
    dmxFSMEnter(dmxFSM.currentState); //führe Entry Bedingungen des neuen States aus
  } else {
    dmxFSM.stateChanged = false; //sind current Stat eund next State identisch, muss er mind. 1x gelaufen sein -> State Changed ist false, damit entry nicht erneut läuft
  }

  dmxFSMDo(dmxFSM.currentState); //mache do Anweisungen des aktuellen States
  dmxFSM.nextState = dmxFSMTransition(dmxFSM.currentState); //überprüfe Transitionsbedingungen, ob ein State Change vorliegt
  
  
}



void initPins() {
  pinMode(GPIO0, INPUT_PULLUP);
  pinMode(GPIO1, INPUT_PULLUP);
  pinMode(GPIO2, OUTPUT);
  pinMode(GPIO3, OUTPUT);

  pinMode(SWSER_ACT, INPUT);
  pinMode(VSENSE, INPUT);

  pinMode(DMX_LED, OUTPUT);
  pinMode(SET_MAX, OUTPUT);
  pinMode(RLY1, OUTPUT);
  pinMode(RLY2, OUTPUT);

  digitalWrite(RLY1, LOW);
  digitalWrite(RLY2, LOW);
  digitalWrite(DMX_LED, LOW);
}

void initTempSensors() {
 
  tSensors.begin();
  tSensors.setWaitForConversion(false);
  if (!tSensors.getAddress(tSens1, 0)) if(sensorValues.debugSerial) dbgSerial.println("Unable to find address for Device 0");
  if (!tSensors.getAddress(tSens2, 1)) {
    if(sensorValues.debugSerial) dbgSerial.println("Unable to find address for Device 1");
    extTemp = 0;
  }
  tSensors.setResolution(tSens1, TEMPERATURE_PRECISION);
  if (extTemp) tSensors.setResolution(tSens2, TEMPERATURE_PRECISION); 
}

void initSensorValues() {
  tSensors.requestTemperatures();
  sensorValues.TempSens1Max = sensorValues.TempSens1Min = sensorValues.TempSens1Curr = tSensors.getTempC(tSens1);
  if(extTemp) {
    sensorValues.TempSens2Max = sensorValues.TempSens2Min = sensorValues.TempSens2Curr = tSensors.getTempC(tSens2);
  } else {
    sensorValues.TempSens2Max = sensorValues.TempSens2Min = sensorValues.TempSens2Curr = 0.0;
  } 
  
  sensorValues.SupplyVoltageMax = sensorValues.SupplyVoltageMin = sensorValues.SupplyVoltageCurr = analogRead(VSENSE) * 0.033;
  sensorValues.debugSerial = digitalRead(SWSER_ACT); 
}

void sensorUpdate() {
  tSensors.requestTemperatures();
  sensorValues.TempSens1Max = sensorValues.TempSens1Min = sensorValues.TempSens1Curr = tSensors.getTempC(tSens1);
  if(extTemp) {
    sensorValues.TempSens2Max = sensorValues.TempSens2Min = sensorValues.TempSens2Curr = tSensors.getTempC(tSens2);
  } else {
    sensorValues.TempSens2Max = sensorValues.TempSens2Min = sensorValues.TempSens2Curr = 0.0;
  }
  sensorValues.SupplyVoltageCurr = analogRead(VSENSE) * 0.033;
  sensorValues.debugSerial = digitalRead(SWSER_ACT);
  sensorValues.GPIO1_VALUE = digitalRead(GPIO1);

  if (sensorValues.TempSens1Curr > sensorValues.TempSens1Max) {
    sensorValues.TempSens1Max = sensorValues.TempSens1Curr;
  }
  if (sensorValues.TempSens1Curr < sensorValues.TempSens1Min) {
    sensorValues.TempSens1Min = sensorValues.TempSens1Curr;
  }
  if (sensorValues.TempSens2Curr > sensorValues.TempSens2Max) {
    sensorValues.TempSens2Max = sensorValues.TempSens2Curr;
  }
  if (sensorValues.TempSens2Curr < sensorValues.TempSens2Min) {
    sensorValues.TempSens2Min = sensorValues.TempSens2Curr;
  }
  if (sensorValues.SupplyVoltageCurr > sensorValues.SupplyVoltageMax) {
    sensorValues.SupplyVoltageMax = sensorValues.SupplyVoltageCurr;
  }
  if (sensorValues.SupplyVoltageCurr < sensorValues.SupplyVoltageMin) {
    sensorValues.SupplyVoltageMin = sensorValues.SupplyVoltageCurr;
  }
}

void initSoftwareSerial() {
  dbgSerial.begin(9600);
  dbgSerial.println("Debug Serial UART initialized.");
  if (sensorValues.debugSerial) {
    dbgSerial.println("Debug Serial deactivated. No Further Debug Info will be sent.");
  } else {
    dbgSerial.println("Debug Serial active. Further Debug Info may follow.");
  }
}

void initDMX() {
  DMXSerial2.init(&rdmInit, processCommand, getSensorValue, SET_MAX);
  dmxParams.noPacketSince = DMXSerial2.noDataSince();
  dmxParams.address = DMXSerial2.getStartAddress();
  dmxParams.personality = DMXSerial2.getPersonalityNumber();
  dmxParams.isIdentifying = DMXSerial2.isIdentifyMode();
  dmxParams.value1 = DMXSerial2.readRelative(0);
  dmxParams.value2 = DMXSerial2.readRelative(1);
  dmxParams.deviceHours = DMXSerial2.getDeviceHours();
  DMXSerial2.tick();
}

void pollDMX() {
  DMXSerial2.tick();
  dmxParams.noPacketSince = DMXSerial2.noDataSince();
  dmxParams.address = DMXSerial2.getStartAddress();
  dmxParams.personality = DMXSerial2.getPersonalityNumber();
  dmxParams.isIdentifying = DMXSerial2.isIdentifyMode();
  dmxParams.value1 = DMXSerial2.readRelative(0);
  dmxParams.value2 = DMXSerial2.readRelative(1);
}

void updateDeviceHours() {
  static unsigned long lastUpdate = 0;
  static unsigned long lastRecordedHours = 0;

  unsigned long now = millis();

  // Check if roughly an hour has passed
  if (now - lastUpdate >= 3600000UL) {
    lastUpdate = now;

    unsigned long currentHours = dmxParams.deviceHours;

    // Only update if the value hasn't already changed externally
    if (currentHours == lastRecordedHours) {
      dmxParams.deviceHours = dmxParams.deviceHours + 1;
      lastRecordedHours = currentHours + 1;
    } else {
      // Something else updated it, just sync our tracking
      lastRecordedHours = currentHours;
    }
    DMXSerial2.setDeviceHours(dmxParams.deviceHours);
  }
}


void dmxFSMEnter(State state) {
  switch (state) {
    case STATE_INIT:
      digitalWrite(DMX_LED, HIGH);
      delay(100);
      digitalWrite(DMX_LED, LOW);
      break;
    case STATE_DMX_OK:
      digitalWrite(DMX_LED, HIGH);
      switch (dmxParams.personality) {
        case 1: //personality 1, 2 CH Relay
          if(dmxParams.value1 >= 127) {
            digitalWrite(RLY1, HIGH);
          } else {
            digitalWrite(RLY1, LOW);
          }
          if(dmxParams.value2 >= 127) {
            digitalWrite(RLY2, HIGH);
          } else {
            digitalWrite(RLY2, LOW);
          }
          break;
        case 2: //personality 2, 1CH XO
          if(dmxParams.value1 >= 127) {
            digitalWrite(RLY1, HIGH);
            digitalWrite(RLY2, LOW);
          } else {
            digitalWrite(RLY1, LOW);
            digitalWrite(RLY2, HIGH);
          }
          break;
        case 3: //personality 3, 1CH XO mit GPIO H
          if(dmxParams.value1 >= 127 && sensorValues.GPIO1_VALUE == 1) {
            digitalWrite(RLY1, HIGH);
            digitalWrite(RLY2, LOW);
          } else {
            digitalWrite(RLY1, LOW);
            digitalWrite(RLY2, HIGH);
          }
          break;
          case 4: //personality 4, 1CH XO mit GPIO L
          if(dmxParams.value1 >= 127 && sensorValues.GPIO1_VALUE == 0) {
            digitalWrite(RLY1, HIGH);
            digitalWrite(RLY2, LOW);
          } else {
            digitalWrite(RLY1, LOW);
            digitalWrite(RLY2, HIGH);
          }
          break; 
      }
    case STATE_DMX_NOK_1:
      digitalWrite(DMX_LED, LOW);
      break;
    case STATE_DMX_NOK_2:
      digitalWrite(DMX_LED, HIGH);
      break;
    case STATE_DMX_IDENTIFY_1:
      digitalWrite(DMX_LED, LOW);
      break;
    case STATE_DMX_IDENTIFY_2:
      digitalWrite(DMX_LED, HIGH);
      break;  
  }
}

void dmxFSMDo(State state) {
  switch (state) {
    case STATE_DMX_OK:
      digitalWrite(DMX_LED, HIGH);
      switch (dmxParams.personality) {
        case 1: //personality 1, 2 CH Relay
          if(dmxParams.value1 >= 127) {
            digitalWrite(RLY1, HIGH);
          } else {
            digitalWrite(RLY1, LOW);
          }
          if(dmxParams.value2 >= 127) {
            digitalWrite(RLY2, HIGH);
          } else {
            digitalWrite(RLY2, LOW);
          }
          break;
        case 2: //personality 2, 1CH XO
          if(dmxParams.value1 >= 127) {
            digitalWrite(RLY1, HIGH);
            digitalWrite(RLY2, LOW);
          } else {
            digitalWrite(RLY1, LOW);
            digitalWrite(RLY2, HIGH);
          }
          break;
        case 3: //personality 3, 1CH XO mit GPIO H
          if(dmxParams.value1 >= 127 && sensorValues.GPIO1_VALUE == 1) {
            digitalWrite(RLY1, HIGH);
            digitalWrite(RLY2, LOW);
          } else {
            digitalWrite(RLY1, LOW);
            digitalWrite(RLY2, HIGH);
          }
          break;
          case 4: //personality 4, 1CH XO mit GPIO L
          if(dmxParams.value1 >= 127 && sensorValues.GPIO1_VALUE == 0) {
            digitalWrite(RLY1, HIGH);
            digitalWrite(RLY2, LOW);
          } else {
            digitalWrite(RLY1, LOW);
            digitalWrite(RLY2, HIGH);
          }
          break; 
      }
    default:
      break;
  }
}

void dmxFSMExit(State state) {
  switch (state) {
    default:
      break;
  }
}

State dmxFSMTransition(State current) {
  unsigned long dT = millis() - dmxFSM.stateStartTime;

  switch (current) {
    case STATE_INIT:
      if (dT > 300)
        return STATE_DMX_OK;
      break;

    case STATE_DMX_OK:
      if (dmxParams.isIdentifying == 1)
        return STATE_DMX_IDENTIFY_1;
      if (dmxParams.noPacketSince >= DMX_ERR_TIMEOUT)
        return STATE_DMX_NOK_1;
      break;

    case STATE_DMX_NOK_1:
      if (dT > SHORT_BLINK_TIME)
        return STATE_DMX_NOK_2;
      if (dmxParams.noPacketSince < DMX_ERR_TIMEOUT)
        return STATE_DMX_OK;
      break;

    case STATE_DMX_NOK_2:
      if (dT > SHORT_BLINK_TIME)
        return STATE_DMX_NOK_1;
      if (dmxParams.noPacketSince < DMX_ERR_TIMEOUT)
        return STATE_DMX_OK;
      break;

    case STATE_DMX_IDENTIFY_1:
      if (dT > LONG_BLINK_TIME)
        return STATE_DMX_IDENTIFY_2;
      if (dmxParams.isIdentifying == 0)
        return STATE_DMX_OK;
      break;

    case STATE_DMX_IDENTIFY_2:
      if (dT > LONG_BLINK_TIME)
        return STATE_DMX_IDENTIFY_1;
      if (dmxParams.isIdentifying == 0)
        return STATE_DMX_OK;
      break;
  }

  return current;
}


bool8 processCommand(struct RDMDATA *rdm, uint16_t *nackReason)
{
  byte CmdClass       = rdm->CmdClass;     // command class
  uint16_t Parameter  = rdm->Parameter;	   // parameter ID
  bool8 handled = false;

// This is a sample of how to return some device specific data
  if (Parameter == SWAPINT(E120_DEVICE_HOURS)) { // 0x0400
    if (CmdClass == E120_GET_COMMAND) {
      if (rdm->DataLength > 0) {
        // Unexpected data
        *nackReason = E120_NR_FORMAT_ERROR;
      } else if (rdm->SubDev != 0) {
        // No sub-devices supported
        *nackReason = E120_NR_SUB_DEVICE_OUT_OF_RANGE;
      } else {
        rdm->DataLength = 4;
        rdm->Data[0] = (dmxParams.deviceHours >> 24) & 0xFF;
        rdm->Data[1] = (dmxParams.deviceHours >> 16) & 0xFF;
        rdm->Data[2] = (dmxParams.deviceHours >> 8) & 0xFF;
        rdm->Data[3] = dmxParams.deviceHours & 0xFF;
        handled = true;
      }
    } else if (CmdClass == E120_SET_COMMAND) {
      // This device doesn't support set
      *nackReason = E120_NR_UNSUPPORTED_COMMAND_CLASS;
    }

  } else if (Parameter == SWAPINT(E120_LAMP_HOURS)) { // 0x0401
    if (CmdClass == E120_GET_COMMAND) {
      if (rdm->DataLength > 0) {
        // Unexpected data
        *nackReason = E120_NR_FORMAT_ERROR;
      } else if (rdm->SubDev != 0) {
        // No sub-devices supported
        *nackReason = E120_NR_SUB_DEVICE_OUT_OF_RANGE;
      } else {
        rdm->DataLength = 4;
        rdm->Data[0] = 0;
        rdm->Data[1] = 0;
        rdm->Data[2] = 0;
        rdm->Data[3] = 1;
        handled = true;
      }
    } else if (CmdClass == E120_SET_COMMAND) {
      // This device doesn't support set
      *nackReason = E120_NR_UNSUPPORTED_COMMAND_CLASS;
    }
  } // if
  
  return handled;
} // processCommand

// This function was registered to the DMXSerial2 library in the initRDM call.
// Here retrieval of sensor values is implemented.
bool8 getSensorValue(uint8_t sensorNr, int16_t *value, int16_t *lowestValue, int16_t *highestValue, int16_t *recordedValue) {
    switch (sensorNr){
      case 0:
        *value = sensorValues.SupplyVoltageCurr;
        *lowestValue = sensorValues.SupplyVoltageMin;
        *highestValue = sensorValues.SupplyVoltageMax;
        return true;
      case 1:
        *value = sensorValues.TempSens1Curr;
        *lowestValue = sensorValues.TempSens1Min;
        *highestValue = sensorValues.TempSens1Max;
        return true;
      case 2:
        *value = sensorValues.TempSens2Curr;
        *lowestValue = sensorValues.TempSens2Min;
        *highestValue = sensorValues.TempSens2Max;
        return true;
    }
    return false;
} // getSensorValue