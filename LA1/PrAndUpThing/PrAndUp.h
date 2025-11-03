#ifndef PRANDUP_H
#define PRANDUP_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h> // ESP32 library for making HTTP requests
#include <Update.h>     // OTA update library
#include <esp_log.h>

// MAC address ///////////////////////////////////////////////////////////////
extern char MAC_ADDRESS[];
void getMAC(char *);

// LED utilities /////////////////////////////////////////////////////////////
void ledOn();
void ledOff();
void blink(int = 1, int = 300);

// debugging infrastructure; setting different DBGs true triggers prints ////
#define dbg(b, s) if(b) Serial.print(s)
#define dln(b, s) if(b) Serial.println(s)
#define startupDBG      true
#define loopDBG         true
#define monitorDBG      true
#define netDBG          true
#define miscDBG         true
#define analogDBG       true
#define otaDBG          true

// a control iterator for slicing up the main loop ///////////////////////////
extern int loopIteration;
extern const int LOOP_ROLLOVER; // how many loops per action sequence

// globals for a wifi access point and webserver /////////////////////////////
extern String apSSID;           // SSID of the AP
extern WebServer webServer;     // a simple web server

// function protos
void startAP();
void printIPs();
void startWebServer();
void handleNotFound();
void handleRoot();
void handleHello();

typedef struct { int position; const char *replacement; } replacement_t;
void getHtml(String& html, const char *[], int, replacement_t [], int);
// getting the length of an array in C can be complex...
// https://stackoverflow.com/questions/37538/how-do-i-determine-the-size-of-my-array-in-c
#define ALEN(a) ((int) (sizeof(a) / sizeof(a[0]))) // only in definition scope!
#define GET_HTML(strout, boiler, repls) \
  getHtml(strout, boiler, ALEN(boiler), repls, ALEN(repls));
void handleSeven();

void initWebServer();
void hndlNotFound();
void hndlRoot();
void hndlWifi();
void hndlWifichz();
void hndlStatus();
void apListForm(String& f);
String ip2str(IPAddress address);

extern int firmwareVersion; // used to check for updates
int doCloudGet(HTTPClient *, String);
void handleOTAProgress(size_t done, size_t total);

#endif
