#include <WiFi.h>
#include <WebServer.h>
#include <unPhone.h>
#include <unPhoneUI0.h>
#include <Adafruit_LSM6DS3TRC.h>                // UNPHONE_SPIN is 9
#include <HTTPClient.h>                         // For making HTTP requests

unPhone u = unPhone("everything");
Adafruit_LSM6DS3TRC imu;

const float threshold = 2.5;                    // sudden movement

float ax, ay, az;
bool fall = false;
bool sendAlert = false;
unsigned long fallTime = 0;
extern char MAC_ADDRESS[13];

// debugging infrastructure; setting different DBGs true triggers prints ////
#define dbg(b, s) if(b) Serial.print(s)
#define dln(b, s) if(b) Serial.println(s)
#define startupDBG      true
#define netDBG          true

// replacement_t and GET_HTML
typedef struct { int position; const char *replacement; } replacement_t;
void getHtml(String& html, const char *[], int, replacement_t [], int);
#define ALEN(a) ((int) (sizeof(a) / sizeof(a[0]))) // only in definition scope!
#define GET_HTML(strout, boiler, repls) \
  getHtml(strout, boiler, ALEN(boiler), repls, ALEN(repls));
void handleSeven();

String apSSID;                  // SSID of the AP
WebServer webServer(80);        // a simple web server

// setup ////////////////////////////////////////////////////////
void setup() {
  // initialise the serial line
  Serial.begin(115200); 

  u.begin();

  startAP();            // fire up the AP...
  initWebServer();      // ...and the web server

  // From Ex10
  // get on the network
  WiFi.begin(); // register MAC first! and add SSID/PSK details if needed
  uint16_t connectionTries = 0;
  Serial.print("trying to connect to Wifi...");
  while(WiFi.status() != WL_CONNECTED && connectionTries < 75) {
    Serial.print(".");
    if(connectionTries++ % 75 == 0) Serial.println("");
    delay(250);
  }
  delay(500); // let things settle for half a second
  Serial.println("connected :)");

  if (!imu.begin_I2C()) {
    Serial.println("IMU init failed!");
    while (1) delay(10);
  } else {
    Serial.println("IMU init success!");
  }
}

// loop ////////////////////////////////////////////////////////
void loop() {
  webServer.handleClient(); // deal with any pending web requests

  if (!fall && fallDetection()) {
    fall = true;
    fallTime = millis();
    sendAlert = false;

    Serial.println("Fall Detected!");

    // If it is fall then change the screen colour to yellow
    u.tftp->fillScreen(HX8357_YELLOW);

    // Show "Cancel"
    u.tftp->setTextSize(2);
    u.tftp->setTextColor(HX8357_BLACK);
    u.tftp->setCursor(125, 20);
    u.tftp->println("Cancel");
    u.tftp->setCursor(10, 50);
    u.tftp->println("By pressing Circle button");

    // Show "Fall Detected"
    u.tftp->setTextSize(4);
    u.tftp->setTextColor(HX8357_BLACK);
    u.tftp->setCursor(110, 200);
    u.tftp->println("FALL");
    u.tftp->setCursor(25, 260);
    u.tftp->println("DETECTED!!!!");

    // Vibrate when fall detected
    u.vibe(true);
    delay(3300);
    u.vibe(false);
  }

  // Click middle button then fall cancelled
  if (fall && u.button2()) {
    fall = false;
    Serial.println("Fall alert cancelled");

    // If it is fall cancelled then change the screen colour to white
    u.tftp->fillScreen(HX8357_WHITE);

    // Show "Fall Cancelled"
    u.tftp->setTextSize(4);
    u.tftp->setTextColor(HX8357_BLACK);
    u.tftp->setCursor(110, 180);
    u.tftp->println("Fall");
    u.tftp->setCursor(50, 240);
    u.tftp->println("Cancelled");

    sendAlert = false;
    delay(200);
  }

  // Wair for a minute if there is no button click then send alert
  if (fall && !sendAlert && (millis() - fallTime > 60000)) {
    Serial.println("No response so sending alert");
    sendMessage();

    // If it is not cacelled then change the screen colour to red
    u.tftp->fillScreen(HX8357_RED);

    // Show "Alert sent"
    u.tftp->setTextSize(4);
    u.tftp->setTextColor(HX8357_BLACK);
    u.tftp->setCursor(90, 150);
    u.tftp->println("Moving");
    u.tftp->setCursor(20, 200);
    u.tftp->println("not detected");
    u.tftp->setCursor(45, 260);
    u.tftp->println("ALERT SENT");

    sendAlert = true;
  }
  delay(100);
}


// WIFI Connection
// startup utilities ////////////////////////////////////////////////////////
void startAP() {
  apSSID = String("Alert-");
  apSSID.concat(MAC_ADDRESS);

  if(! WiFi.mode(WIFI_AP_STA))
    dln(startupDBG, "failed to set Wifi mode");
  if(! WiFi.softAP(apSSID.c_str(), "alertpassword"))
    dln(startupDBG, "failed to start soft AP");
  printIPs();
}
void printIPs() {
  if(startupDBG) { // easier than the debug macros for multiple lines etc.
    Serial.print("AP SSID: ");
    Serial.print(apSSID);
    Serial.print("; IP address(es): local=");
    Serial.print(WiFi.localIP());
    Serial.print("; AP=");
    Serial.println(WiFi.softAPIP());
  }
  if(netDBG)
    WiFi.printDiag(Serial);
}

// Ex07 template
const char *templatePage[] = {    
  "<html><head><title>",                                                //  0
  "default title",                                                      //  1
  "</title>\n",                                                         //  2
  "<meta charset='utf-8'>",                                             //  3
  "<meta name='viewport' content='width=device-width, initial-scale=1.0'>\n"
  "<style>body{background:#FFF; color: #000; font-family: sans-serif;", //  4
  "font-size: 150%;}</style>\n",                                        //  5
  "</head><body>\n",                                                    //  6
  "<h2>Welcome to Thing!</h2>\n",                                       //  7
  "<!-- page payload goes here... -->\n",                               //  8
  "<!-- ...and/or here... -->\n",                                       //  9
  "\n<p><a href='/'>Home</a>&nbsp;&nbsp;&nbsp;</p>\n",                  // 10
  "</body></html>\n\n",                                                 // 11
};

void initWebServer() {
  // register callbacks to handle different paths
  webServer.on("/", hndlRoot);              // slash
  webServer.onNotFound(hndlNotFound);       // 404s...
  webServer.on("/generate_204", hndlRoot);  // Android captive portal support
  webServer.on("/L0", hndlRoot);            // TODO is this...
  webServer.on("/L2", hndlRoot);            // ...IoS captive portal...
  webServer.on("/ALL", hndlRoot);           // ...stuff?
  webServer.on("/wifi", hndlWifi);          // page for choosing an AP
  webServer.on("/wifichz", hndlWifichz);    // landing page for AP form submit
  webServer.on("/status", hndlStatus);      // status check, e.g. IP address

  webServer.begin();
  dln(startupDBG, "HTTP server started");
}

// webserver handler callbacks
void hndlNotFound() {
  dbg(netDBG, "URI Not Found: ");
  dln(netDBG, webServer.uri());
  webServer.send(200, "text/plain", "URI Not Found");
}
void hndlRoot() {
  dln(netDBG, "serving page notionally at /");
  replacement_t repls[] = { // the elements to replace in the boilerplate
    {  1, apSSID.c_str() },
    {  8, "" },
    {  9, "<p>Choose a <a href=\"wifi\">wifi access point</a>.</p>" },
    { 10, "<p>Check <a href='/status'>wifi status</a>.</p>" },
  };
  String htmlPage = ""; // a String to hold the resultant page
  GET_HTML(htmlPage, templatePage, repls);
  webServer.send(200, "text/html", htmlPage);
}
void hndlWifi() {
  dln(netDBG, "serving page at /wifi");

  String form = ""; // a form for choosing an access point and entering key
  apListForm(form);
  replacement_t repls[] = { // the elements to replace in the boilerplate
    { 1, apSSID.c_str() },
    { 7, "<h2>Network configuration</h2>\n" },
    { 8, "" },
    { 9, form.c_str() },
  };
  String htmlPage = ""; // a String to hold the resultant page
  GET_HTML(htmlPage, templatePage, repls);

  webServer.send(200, "text/html", htmlPage);
}
void hndlWifichz() {
  dln(netDBG, "serving page at /wifichz");

  String title = "<h2>Joining wifi network...</h2>";
  String message = "<p>Check <a href='/status'>wifi status</a>.</p>";

  String ssid = "";
  String key = "";
  for(uint8_t i = 0; i < webServer.args(); i++ ) {
    if(webServer.argName(i) == "ssid")
      ssid = webServer.arg(i);
    else if(webServer.argName(i) == "key")
      key = webServer.arg(i);
  }

  if(ssid == "") {
    message = "<h2>Ooops, no SSID...?</h2>\n<p>Looks like a bug :-(</p>";
  } else {
    char ssidchars[ssid.length()+1];
    char keychars[key.length()+1];
    ssid.toCharArray(ssidchars, ssid.length()+1);
    key.toCharArray(keychars, key.length()+1);
    WiFi.begin(ssidchars, keychars);
  }

  replacement_t repls[] = { // the elements to replace in the template
    { 1, apSSID.c_str() },
    { 7, title.c_str() },
    { 8, "" },
    { 9, message.c_str() },
  };
  String htmlPage = "";     // a String to hold the resultant page
  GET_HTML(htmlPage, templatePage, repls);

  webServer.send(200, "text/html", htmlPage);
}
void hndlStatus() {         // UI for checking connectivity etc.
  dln(netDBG, "serving page at /status");

  String s = "";
  s += "<ul>\n";
  s += "\n<li>SSID: ";
  s += WiFi.SSID();
  s += "</li>";
  s += "\n<li>Status: ";
  switch(WiFi.status()) {
    case WL_IDLE_STATUS:
      s += "WL_IDLE_STATUS</li>"; break;
    case WL_NO_SSID_AVAIL:
      s += "WL_NO_SSID_AVAIL</li>"; break;
    case WL_SCAN_COMPLETED:
      s += "WL_SCAN_COMPLETED</li>"; break;
    case WL_CONNECTED:
      s += "WL_CONNECTED</li>"; break;
    case WL_CONNECT_FAILED:
      s += "WL_CONNECT_FAILED</li>"; break;
    case WL_CONNECTION_LOST:
      s += "WL_CONNECTION_LOST</li>"; break;
    case WL_DISCONNECTED:
      s += "WL_DISCONNECTED</li>"; break;
    default:
      s += "unknown</li>";
  }

  s += "\n<li>Local IP: ";     s += ip2str(WiFi.localIP());
  s += "</li>\n";
  s += "\n<li>Soft AP IP: ";   s += ip2str(WiFi.softAPIP());
  s += "</li>\n";
  s += "\n<li>AP SSID name: "; s += apSSID;
  s += "</li>\n";

  s += "</ul></p>";

  replacement_t repls[] = { // the elements to replace in the boilerplate
    { 1, apSSID.c_str() },
    { 7, "<h2>Status</h2>\n" },
    { 8, "" },
    { 9, s.c_str() },
  };
  String htmlPage = ""; // a String to hold the resultant page
  GET_HTML(htmlPage, templatePage, repls);

  webServer.send(200, "text/html", htmlPage);
}

void apListForm(String& f) { // utility to create a form for choosing AP
  const char *checked = " checked";
  int n = WiFi.scanNetworks();
  dbg(netDBG, "scan done: ");

  if (n < 0) {
    WiFi.disconnect();
    dln(netDBG, "no networks found");
    f += "No wifi access points found :-( ";
    f += "<a href='/'>Back</a><br/><a href='/wifi'>Try again?</a></p>\n";
    return;
  }
  else if(n == 0) {
    dln(netDBG, "no networks found");
    f += "No wifi access points found :-( ";
    f += "<a href='/'>Back</a><br/><a href='/wifi'>Try again?</a></p>\n";
  } else {
    dbg(netDBG, n); dln(netDBG, " networks found");
    f += "<p>Wifi access points available:</p>\n"
         "<p><form method='POST' action='wifichz'> ";
    for(int i = 0; i < n; ++i) {
      f.concat("<input type='radio' name='ssid' value='");
      f.concat(WiFi.SSID(i));
      f.concat("'");
      f.concat(checked);
      f.concat(">");
      f.concat(WiFi.SSID(i));
      f.concat(" (");
      f.concat(WiFi.RSSI(i));
      f.concat(" dBm)");
      f.concat("<br/>\n");
      checked = "";
    }
    f += "<br/>Pass key: <input type='textarea' name='key'><br/><br/> ";
    f += "<input type='submit' value='Submit'></form></p>";
  }
}
String ip2str(IPAddress address) { // utility for printing IP addresses
  return
    String(address[0]) + "." + String(address[1]) + "." +
    String(address[2]) + "." + String(address[3]);
}

// From Ex07
void getHtml( // turn array of strings & set of replacements into a String
  String& html, const char *boiler[], int boilerLen,
  replacement_t repls[], int replsLen
) {
  for(int i = 0, j = 0; i < boilerLen; i++) {
    if(j < replsLen && repls[j].position == i)
      html.concat(repls[j++].replacement);
    else
      html.concat(boiler[i]);
  }
}


// Motion Detecting if it is fall or not
bool fallDetection() {
  imu.readAcceleration(ax, ay, az);
  float parameter = sqrt(ax * ax + ay * ay + az * az);

  // Initialise
  static unsigned long movingTime = 0;
  static bool moved = false;

  // Checking the movement
  if (parameter >= threshold) {
    moved = true;
    movingTime = millis();
  }

  // Checking the movement stopped for long time after moved more than threshold 
  if (moved && (millis() - movingTime > 10000)) {
    float stillness = abs(parameter - 1.0);
    if (stillness < 0.2){
      moved = false;
      Serial.println("Fall detected");
      return true;
    }
  }

  return false;
}

// Send message when fall detected
// If 'Receive a web request' then 'Send an SMS'
// Make 'Send a web request'
HTTPClient http;

void sendMessage() {
  String ifttt_key = "https://maker.ifttt.com/trigger/fall_detected/with/key/d5vhQ_j78il0bI71zg_XC7";

  http.begin(ifttt_key);
  int respCode = http.GET();

  if(respCode > 0) { // check response code (-ve on failure)
    Serial.printf("Got response! rtn code: %d\n", respCode);
  }
  else {
    Serial.printf("couldn't get response! rtn code: %d\n", respCode);
  }
  http.end(); // free resources
}
