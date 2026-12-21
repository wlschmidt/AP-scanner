/*  Rui Santos & Sara Santos - Random Nerd Tutorials
    THIS EXAMPLE WAS TESTED WITH THE FOLLOWING HARDWARE:
    1) ESP32-2432S028R 2.8 inch 240×320 also known as the Cheap Yellow Display (CYD): https://makeradvisor.com/tools/cyd-cheap-yellow-display-esp32-2432s028r/
      SET UP INSTRUCTIONS: https://RandomNerdTutorials.com/cyd/
    2) REGULAR ESP32 Dev Board + 2.8 inch 240x320 TFT Display: https://makeradvisor.com/tools/2-8-inch-ili9341-tft-240x320/ and https://makeradvisor.com/tools/esp32-dev-board-wi-fi-bluetooth/
      SET UP INSTRUCTIONS: https://RandomNerdTutorials.com/esp32-tft/
    Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files.
    The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
*/

#include <SPI.h>
#include "WiFi.h"
/*  Install the "TFT_eSPI" library by Bodmer to interface with the TFT Display - https://github.com/Bodmer/TFT_eSPI
    *** IMPORTANT: User_Setup.h available on the internet will probably NOT work with the examples available at Random Nerd Tutorials ***
    *** YOU MUST USE THE User_Setup.h FILE PROVIDED IN THE LINK BELOW IN ORDER TO USE THE EXAMPLES FROM RANDOM NERD TUTORIALS ***
    FULL INSTRUCTIONS AVAILABLE ON HOW CONFIGURE THE LIBRARY: https://RandomNerdTutorials.com/cyd/ or https://RandomNerdTutorials.com/esp32-tft/   */
#include <TFT_eSPI.h>

// Install the "XPT2046_Touchscreen" library by Paul Stoffregen to use the Touchscreen - https://github.com/PaulStoffregen/XPT2046_Touchscreen
// Note: this library doesn't require further configuration
#include <XPT2046_Touchscreen.h>
#include <TinyGPS++.h>

TFT_eSPI tft = TFT_eSPI();
TFT_eSPI_Button scanToggleButton;
// Touchscreen pins
#define XPT2046_IRQ 36   // T_IRQ
#define XPT2046_MOSI 32  // T_DIN
#define XPT2046_MISO 39  // T_OUT
#define XPT2046_CLK 25   // T_CLK
#define XPT2046_CS 33    // T_CS

SPIClass touchscreenSPI = SPIClass(VSPI);

XPT2046_Touchscreen touchscreen(XPT2046_CS, XPT2046_IRQ);

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240
#define FONT_SIZE 2

static const int GPSRxPin = 35;
static const int GPSTxPin = -1;
static const uint32_t GPSBaud = 9600;

TinyGPSPlus gps;
HardwareSerial gpsSerial(2);

// Touchscreen coordinates: (x, y) and pressure (z)
int x, y, z;
bool scanning = false;
bool runScan = false;

char pos[40];

String encryptionTypeToString(wifi_auth_mode_t encryptionType) {
  switch (encryptionType) {
    case WIFI_AUTH_OPEN:            return "Open";
    case WIFI_AUTH_WEP:             return "WEP";
    case WIFI_AUTH_WPA_PSK:         return "WPA";
    case WIFI_AUTH_WPA2_PSK:        return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA+WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-EAP";
    case WIFI_AUTH_WPA3_PSK:        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2+WPA3";
    case WIFI_AUTH_WAPI_PSK:        return "WAPI";
    default:                        return "Unknown";
  }
}

// Print Touchscreen info about X, Y and Pressure (Z) on the Serial Monitor
void printTouchToSerial(int touchX, int touchY, int touchZ) {
  Serial.print("X = ");
  Serial.print(touchX);
  Serial.print(" | Y = ");
  Serial.print(touchY);
  Serial.print(" | Pressure = ");
  Serial.print(touchZ);
  Serial.println();
}

// Print Touchscreen info about X, Y and Pressure (Z) on the TFT Display
void printTouchToDisplay(int touchX, int touchY, int touchZ) {
  // Clear TFT screen
  tft.fillScreen(TFT_WHITE);
  tft.setTextColor(TFT_BLACK, TFT_WHITE);

  int centerX = SCREEN_WIDTH / 2;
  int textY = 80;
 
  String tempText = "X = " + String(touchX);
  tft.drawCentreString(tempText, centerX, textY, FONT_SIZE);

  textY += 20;
  tempText = "Y = " + String(touchY);
  tft.drawCentreString(tempText, centerX, textY, FONT_SIZE);

  textY += 20;
  tempText = "Pressure = " + String(touchZ);
  tft.drawCentreString(tempText, centerX, textY, FONT_SIZE);
}

void displayNetwork(int line, String text)
{
  if (line == 0)
  {
    tft.fillRect(0,0,320,200,TFT_WHITE);
    
    tft.setTextColor(TFT_BLACK, TFT_WHITE);
  }
  tft.drawString(text,0,line*12);
}

void displayGpsInfo()
{
  tft.fillRect(0,12*19,320,12,TFT_WHITE);
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  if (gps.location.isValid())
  {
    Serial.print("Lat: ");
    Serial.print(gps.location.lat(),6);
    Serial.print("Lng: ");
    Serial.print(gps.location.lng(),6);
    memset(pos,0,sizeof(pos));
    snprintf(pos,sizeof(pos),"Lat: %f Lng: %f", gps.location.lat(), gps.location.lng());
    tft.drawString(pos, 10, 12*19);
  }
  else
  {
    Serial.print("Location: INVALID (Waiting for GPS fix)");
    tft.drawString("No GPS",10,19*12);
  }
  Serial.print(" | Satellites: ");
  if (gps.satellites.isValid())
  {
    Serial.print(gps.satellites.value());
  }
  else
  {
    Serial.print("0");
  }
  Serial.println();
}

void drawStartStopButton()
{
  uint16_t fillColor = runScan ? TFT_RED : TFT_DARKGREEN;
  if(scanning && !runScan)
  {
    fillColor = TFT_YELLOW;
  }
  const char* label = runScan ? "Stop scan" : "Start scan";
  scanToggleButton.initButton(&tft, 200,200,100,30,TFT_WHITE, fillColor, TFT_WHITE, "", 1);
  scanToggleButton.drawButton(false, (char *)label);
}

void setup() {
  Serial.begin(115200);
  gpsSerial.begin(GPSBaud,SERIAL_8N1,GPSRxPin,GPSTxPin);
  Serial.println("GPS Serial port initialized...");

  // Start the SPI for the touchscreen and init the touchscreen
  touchscreenSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  touchscreen.begin(touchscreenSPI);
  // Set the Touchscreen rotation in landscape mode
  // Note: in some displays, the touchscreen might be upside down, so you might need to set the rotation to 3: touchscreen.setRotation(3);
  touchscreen.setRotation(1);

  // Start the tft display
  tft.init();
  // Set the TFT display rotation in landscape mode
  tft.setRotation(1);

  // Clear the screen before writing to it
  tft.fillScreen(TFT_WHITE);
  tft.setTextColor(TFT_BLACK, TFT_WHITE);
  
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  drawStartStopButton();
}

void loop() {
  char buffer[128];
  memset(&buffer,0, sizeof(buffer));
  delay(100);
  Serial.print("Loop iteration starting.  Wifi scan currently running: ");
  Serial.println(scanning);
  while (gpsSerial.available()>10)
  {
    if (gps.encode(gpsSerial.read()))
    {
      displayGpsInfo();
    }
  }
  if (runScan || scanning)
  {
    if (!scanning)
    {
      Serial.println("Scanning for networks");
      WiFi.scanNetworks(true);
      scanning = true;
    }
    int wifiScanStatus = WiFi.scanComplete();
    if ((scanning) && wifiScanStatus >= 0)
    {
      if (wifiScanStatus == 0)
      {
	      Serial.println("No networks found");
      }
      else
      {
	      Serial.print(wifiScanStatus);
	      Serial.println(" networks found");
        
	      for (int i=0;i<wifiScanStatus;i++)
	      {
          String secure = "";
          if (WiFi.encryptionType(i) == WIFI_AUTH_OPEN)
          {
            secure = "(OPEN)";
          }
          else
          {
            secure = "(Secure): ";
          }
          secure += encryptionTypeToString(WiFi.encryptionType(i));
          sprintf(buffer,"%d : %s - %lddb - %s", i+1, WiFi.SSID(i).c_str(), WiFi.RSSI(i), secure.c_str());
          String data = buffer;
          Serial.println(data);
          displayNetwork(i,data);
	      }
      }
      scanning = false;
      WiFi.scanDelete();
    }
  }
  if (touchscreen.touched())
  {
    TS_Point p = touchscreen.getPoint();
    int touchX = map(p.x, 200, 3800, 0, 319);
    int touchY = map(p.y, 200, 3800, 0, 239);
    if (scanToggleButton.contains(touchX, touchY))
    {
      runScan = !runScan;
    }
  }
  drawStartStopButton();
}

