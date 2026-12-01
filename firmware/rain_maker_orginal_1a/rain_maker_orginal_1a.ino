/**********************************************************************************
 *  TITLE: ESP RainMaker + Manual control upto 1-8 Relays using ESP32 with EEPROM
 *         (Includes Double-Clap Sound Sensor Logic, WebSerial, & WiFi Reconnect)
 **********************************************************************************/

#include <EEPROM.h>
#include "RMaker.h"
#include "WiFi.h"
#include "WiFiProv.h"
#include <AceButton.h>

// WebSerial Libraries
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <WebSerial.h>

using namespace ace_button;

// Create WebServer object on port 8080 to avoid RainMaker conflicts
AsyncWebServer server(8080);

//==================================================
// USER CONFIGURATION
//==================================================

const uint8_t MAX_RELAYS = 8;  // Don't change it now
const uint8_t TOTAL_RELAYS = 2;   // Max 8 Relay

const bool RELAY_ACTIVE_LOW   = true;   // Relay Logic
const bool USE_LATCHED_SWITCH = true;  // Switch Type
const bool ENABLE_EEPROM      = true;   // EEPROM

#define EEPROM_SIZE 32

// Provisioning
const char *service_name = "PROV_LivingRoom";
const char *pop          = "CHANGE_THIS_POP";
const char *nodeName     = "Bed_Room_Node";

// Device Names
const char *deviceName[MAX_RELAYS] =
{
  "Light 1", "Light 2", "Relay 3", "Relay 4",
  "Relay 5", "Relay 6", "Relay 7", "Relay 8"
};

// Relay GPIO
const uint8_t relayPin[MAX_RELAYS] = { 25, 26, 21, 19, 18, 5, 23, 22 };

// Switch GPIO
const uint8_t switchPin[MAX_RELAYS] = { 32, 33, 14, 13, 12, 27, 15, 4 };

// Sound Sensor GPIO
const uint8_t SOUND_PIN = 27;

// Other GPIO
const uint8_t wifiLed    = 2;
const uint8_t gpio_reset = 0;

//==================================================
// GLOBAL VARIABLES
//==================================================

bool relayState[MAX_RELAYS] = {false};

uint8_t relayIndex0 = 0;
uint8_t relayIndex1 = 1;
uint8_t relayIndex2 = 2;
uint8_t relayIndex3 = 3;
uint8_t relayIndex4 = 4;
uint8_t relayIndex5 = 5;
uint8_t relayIndex6 = 6;
uint8_t relayIndex7 = 7;

// Sound Sensor Variables
int previousSound = HIGH;            
int clapCount = 0;                   
unsigned long clapWindowStart = 0;   
unsigned long clapLastTime = 0;      
const unsigned long CLAP_WINDOW = 400;   
const unsigned long CLAP_MIN_GAP = 50;   

// AceButton Objects
ButtonConfig buttonConfig[MAX_RELAYS];
AceButton button1(&buttonConfig[0]);
AceButton button2(&buttonConfig[1]);
AceButton button3(&buttonConfig[2]);
AceButton button4(&buttonConfig[3]);
AceButton button5(&buttonConfig[4]);
AceButton button6(&buttonConfig[5]);
AceButton button7(&buttonConfig[6]);
AceButton button8(&buttonConfig[7]);

AceButton* buttons[MAX_RELAYS] = { &button1, &button2, &button3, &button4, &button5, &button6, &button7, &button8 };

//==================================================
// FUNCTION DECLARATIONS
//==================================================
void buttonEvent(AceButton *button, uint8_t eventType, uint8_t buttonState);
void updateRainMakerSwitch(uint8_t relay, bool state);
void write_callback(Device *device, Param *param, const param_val_t val, void *priv_data, write_ctx_t *ctx);

// WebSerial message callback
void recvMsg(uint8_t *data, size_t len){
  String d = "";
  for(int i=0; i < len; i++){
    d += char(data[i]);
  }
  Serial.println(d);
  WebSerial.println("Received: " + d);
}

void sysProvEvent(arduino_event_t *sys_event)
{
  switch (sys_event->event_id)
  {
    case ARDUINO_EVENT_PROV_START:
      Serial.printf("Provisioning Started : %s\n", service_name);
      printQR(service_name, pop, "ble");
      digitalWrite(wifiLed, LOW);
      break;
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      Serial.println("WiFi Connected");
      digitalWrite(wifiLed, HIGH);
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println("WiFi Disconnected. Attempting to reconnect...");
      digitalWrite(wifiLed, LOW);
      WiFi.reconnect(); // <--- Reconnects automatically if router turns off
      break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.print("WiFi Connected! IP Address: ");
      Serial.println(WiFi.localIP());
      break;
    default:
      break;
  }
}

//==================================================
// HANDLE RESET BUTTONS
//==================================================

void checkResetButtons()
{
  if (digitalRead(gpio_reset) == LOW)
  {
    delay(50);   // Debounce
    if (digitalRead(gpio_reset) == LOW)
    {
      uint32_t startTime = millis();
      while (digitalRead(gpio_reset) == LOW)
      {
        delay(20);
      }
      delay(50);   // Release debounce

      uint32_t pressDuration = millis() - startTime;

      if (pressDuration >= 10000)
      {
        Serial.println("Factory Reset Triggered");
        WebSerial.println("Factory Reset Triggered");
        RMakerFactoryReset(2);
      }
      else if (pressDuration >= 3000)
      {
        Serial.println("WiFi Reset Triggered");
        WebSerial.println("WiFi Reset Triggered");
        RMakerWiFiReset(2);
      }
    }
  }
}

//==================================================
// RAINMAKER SWITCH OBJECTS
//==================================================

static Switch my_switch1((char *)deviceName[0], &relayIndex0);
static Switch my_switch2((char *)deviceName[1], &relayIndex1);
static Switch my_switch3((char *)deviceName[2], &relayIndex2);
static Switch my_switch4((char *)deviceName[3], &relayIndex3);
static Switch my_switch5((char *)deviceName[4], &relayIndex4);
static Switch my_switch6((char *)deviceName[5], &relayIndex5);
static Switch my_switch7((char *)deviceName[6], &relayIndex6);
static Switch my_switch8((char *)deviceName[7], &relayIndex7);

//==================================================
// EEPROM FUNCTIONS
//==================================================

void writeEEPROM(uint8_t addr, bool state)
{
  if (!ENABLE_EEPROM) return;
  if (EEPROM.read(addr) != state)
  {
      EEPROM.write(addr, state);
      EEPROM.commit();
  }
}

bool readEEPROM(uint8_t addr)
{
  if (!ENABLE_EEPROM) return false;
  return EEPROM.read(addr);
}

//==================================================
// RELAY FUNCTIONS
//==================================================

void setRelay(uint8_t relayIndex, bool state, bool saveToEEPROM = true)
{
  if (relayIndex >= TOTAL_RELAYS) return;

  relayState[relayIndex] = state;

  if (RELAY_ACTIVE_LOW)
    digitalWrite(relayPin[relayIndex], !state);
  else
    digitalWrite(relayPin[relayIndex], state);

  if (saveToEEPROM) writeEEPROM(relayIndex, state);
}

//==================================================
// CLAP CONTROL
//==================================================

void clapControl()
{
  unsigned long now = millis();
  int sensorState = digitalRead(SOUND_PIN);

  if (sensorState == LOW && previousSound == HIGH)
  {
    if (clapCount == 0)
    {
      clapWindowStart = now;
      clapLastTime = now;
      clapCount = 1;
      Serial.println("CLAP detected (1)");
      WebSerial.println("CLAP detected (1)");
    }
    else
    {
      if (now - clapLastTime >= CLAP_MIN_GAP)
      {
        clapCount++;
        clapLastTime = now;
        Serial.printf("CLAP detected (%d)\n", clapCount);
        WebSerial.printf("CLAP detected (%d)\n", clapCount);
      }
    }
  }
  previousSound = sensorState;

  if (clapCount > 0 && (now - clapWindowStart >= CLAP_WINDOW))
  {
    if (clapCount == 2)
    {
      bool newState = !relayState[0];
      setRelay(0, newState);
      updateRainMakerSwitch(0, newState);

      Serial.printf("DOUBLE CLAP -> LIGHT 1: %s\n", newState ? "ON" : "OFF");
      WebSerial.printf("DOUBLE CLAP -> LIGHT 1: %s\n", newState ? "ON" : "OFF");
    }
    clapCount = 0;
  }
}

//==================================================
// HARDWARE INITIALIZATION
//==================================================

void restoreRelayStates()
{
  for (uint8_t i = 0; i < TOTAL_RELAYS; i++)
  {
    if (ENABLE_EEPROM)
      setRelay(i, readEEPROM(i), false);
    else
      setRelay(i, false, false);
  }
}

void initializeGPIO()
{
  for (uint8_t i = 0; i < TOTAL_RELAYS; i++)
  {
    pinMode(relayPin[i], OUTPUT);
    if (RELAY_ACTIVE_LOW)
      digitalWrite(relayPin[i], HIGH);
    else
      digitalWrite(relayPin[i], LOW);
  }

  for (uint8_t i = 0; i < TOTAL_RELAYS; i++) pinMode(switchPin[i], INPUT_PULLUP);
  
  pinMode(SOUND_PIN, INPUT);
  previousSound = digitalRead(SOUND_PIN);
  pinMode(wifiLed, OUTPUT);
  digitalWrite(wifiLed, LOW);
  pinMode(gpio_reset, INPUT_PULLUP);
}

//==================================================
// INITIALIZE BUTTONS
//==================================================

void initializeButtons()
{
  for (uint8_t i = 0; i < TOTAL_RELAYS; i++)
  {
    buttonConfig[i].setEventHandler(buttonEvent);
    buttonConfig[i].setDebounceDelay(30);
    buttonConfig[i].setClickDelay(200);
    buttons[i]->init(switchPin[i]);
  }
}

//==================================================
// BUTTON EVENT HANDLER
//==================================================

void buttonEvent(AceButton *button, uint8_t eventType, uint8_t buttonState)
{
  uint8_t relay = 255;
  for (uint8_t i = 0; i < TOTAL_RELAYS; i++)
  {
    if (button == buttons[i])
    {
      relay = i;
      break;
    }
  }
  if (relay == 255) return;

  bool newState;
  if (USE_LATCHED_SWITCH)
  {
    if (eventType == AceButton::kEventPressed)
      newState = true;
    else if (eventType == AceButton::kEventReleased)
      newState = false;
    else
      return;
  }
  else
  {
    if (eventType != AceButton::kEventReleased) return;
    newState = !relayState[relay];
  }

  setRelay(relay, newState);

  Serial.printf("Relay %d -> %s\n", relay + 1, newState ? "ON" : "OFF");
  WebSerial.printf("Relay %d -> %s\n", relay + 1, newState ? "ON" : "OFF");

  updateRainMakerSwitch(relay, newState);
}

//==================================================
// UPDATE RAINMAKER SWITCH
//==================================================

void updateRainMakerSwitch(uint8_t relay, bool state)
{
  switch (relay)
  {
    case 0: my_switch1.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
    case 1: my_switch2.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
    case 2: my_switch3.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
    case 3: my_switch4.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
    case 4: my_switch5.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
    case 5: my_switch6.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
    case 6: my_switch7.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
    case 7: my_switch8.updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, state); break;
  }
}

//==================================================
// INITIALIZE RAINMAKER
//==================================================

void initializeRainMaker()
{
  Node my_node = RMaker.initNode(nodeName);

  if (TOTAL_RELAYS >= 1) { my_switch1.addCb(write_callback); my_node.addDevice(my_switch1); }
  if (TOTAL_RELAYS >= 2) { my_switch2.addCb(write_callback); my_node.addDevice(my_switch2); }
  if (TOTAL_RELAYS >= 3) { my_switch3.addCb(write_callback); my_node.addDevice(my_switch3); }
  if (TOTAL_RELAYS >= 4) { my_switch4.addCb(write_callback); my_node.addDevice(my_switch4); }
  if (TOTAL_RELAYS >= 5) { my_switch5.addCb(write_callback); my_node.addDevice(my_switch5); }
  if (TOTAL_RELAYS >= 6) { my_switch6.addCb(write_callback); my_node.addDevice(my_switch6); }
  if (TOTAL_RELAYS >= 7) { my_switch7.addCb(write_callback); my_node.addDevice(my_switch7); }
  if (TOTAL_RELAYS >= 8) { my_switch8.addCb(write_callback); my_node.addDevice(my_switch8); }

  RMaker.enableOTA(OTA_USING_PARAMS);
  RMaker.enableTZService();
  RMaker.enableSchedule();
  RMaker.start();

  WiFi.onEvent(sysProvEvent);
  WiFiProv.beginProvision(WIFI_PROV_SCHEME_BLE, WIFI_PROV_SCHEME_HANDLER_FREE_BTDM, WIFI_PROV_SECURITY_1, pop, service_name);

  for (uint8_t i = 0; i < TOTAL_RELAYS; i++) updateRainMakerSwitch(i, relayState[i]);

  Serial.println("RainMaker Started");
}

void write_callback(Device *device, Param *param, const param_val_t val, void *priv_data, write_ctx_t *ctx)
{
  if (strcmp(param->getParamName(), ESP_RMAKER_DEF_POWER_NAME) != 0) return;

  bool state = val.val.b;
  uint8_t relay = *(uint8_t *)priv_data;

  if (relay >= TOTAL_RELAYS) return;

  setRelay(relay, state);
  updateRainMakerSwitch(relay, state);

  Serial.printf("App -> %s : %d\n", device->getDeviceName(), state);
  WebSerial.printf("App -> %s : %d\n", device->getDeviceName(), state);
}

//==================================================
// DEBUG
//==================================================

void printConfiguration()
{
  Serial.println("\n==============================");
  Serial.println("ESP32 Universal RainMaker + Clap + WebSerial");
  Serial.println("==============================");
}

//==================================================
// SETUP
//==================================================

void setup()
{
  Serial.begin(115200);
  
  // Enable automatic WiFi reconnect
  WiFi.setAutoReconnect(true);

  if (ENABLE_EEPROM) EEPROM.begin(EEPROM_SIZE);

  printConfiguration();
  initializeGPIO();
  restoreRelayStates();
  initializeButtons();
  initializeRainMaker();

  // Initialize WebSerial (using v1.4.0 syntax)
  WebSerial.begin(&server);
  WebSerial.msgCallback(recvMsg);
  server.begin();

  Serial.println("\nHardware Initialized Successfully");
}

//==================================================
// LOOP
//==================================================

void loop()
{
  for (uint8_t i = 0; i < TOTAL_RELAYS; i++) buttons[i]->check();
  checkResetButtons();
  clapControl(); 
}
