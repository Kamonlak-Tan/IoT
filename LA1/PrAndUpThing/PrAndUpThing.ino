// PrAndUpThing.ino

// put your code here
#include "PrAndUp.h"

char MAC_ADDRESS[13]; // MAC addresses are 12 chars, plus the NULL terminator

// Provisioning can use Ex06
// globals
String apSSID;                  // SSID of the AP
WebServer webServer(80);        // a simple web server

// IP address and port number
#define FIRMWARE_SERVER_IP_ADDR "10.212.75.224"
#define FIRMWARE_SERVER_PORT    "8000"

int firmwareVersion = 5;

// LEDs are assigned to pins 6, 9 and 12
const int red = 6;
const int yellow = 9;
const int green = 12;

// setup
void setup() {
  Serial.begin(115200); // initialise the serial line
  getMAC(MAC_ADDRESS);  // store the MAC address as a chip identifier

  dln(startupDBG, "\nsetup..."); // debug printout
  Serial.printf("running firmware is at version %d\n", firmwareVersion);

  pinMode(LED_BUILTIN, OUTPUT);       // set up GPIO pin for built-in LED
  pinMode(red, OUTPUT);
  pinMode(yellow, OUTPUT);
  pinMode(green, OUTPUT);

  startAP();            // fire up the AP...
  initWebServer();      // ...and the web server

  // Indicate provisioning process
  digitalWrite(red, HIGH);  // Turn on red LED to show provisioning process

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

  // Turn off red LED, turn on yellow LED for firmware download
  digitalWrite(red, LOW);
  digitalWrite(yellow, HIGH);

  // materials for doing an HTTPS GET on github from the BinFiles/ dir
  HTTPClient http;
  int respCode;
  int highestAvailableVersion = -1;

  // // read the version file from the cloud
  // respCode = doCloudGet(&http, "version.txt");
  // if(respCode > 0) // check response code (-ve on failure)
  //   highestAvailableVersion = atoi(http.getString().c_str());
  // else
  //   Serial.printf("couldn't get version! rtn code: %d\n", respCode);
  // http.end(); // free resources

  // // do we know the latest version, and does the firmware need updating?
  // if(respCode < 0) {
  //   return;
  // } else if(firmwareVersion >= highestAvailableVersion) {
  //   Serial.printf("firmware is up to date\n");
  //   return;
  // }

  respCode = doCloudGet(&http, "version.txt");
  if (respCode <= 0) { // if there's an issue fetching the version
    Serial.printf("Couldn't get version! Return code: %d\n", respCode);
    digitalWrite(yellow, LOW);
    digitalWrite(red, HIGH);  // Indicate failure with red LED
    return; // Stop further execution if version retrieval fails
  }
  highestAvailableVersion = atoi(http.getString().c_str());
  http.end(); // free resources

  // do we know the latest version, and does the firmware need updating?
  if (firmwareVersion >= highestAvailableVersion) {
    Serial.printf("Firmware is up to date\n");
    return;
  }

  // do a firmware update
  Serial.printf(
    "upgrading firmware from version %d to version %d\n",
    firmwareVersion, highestAvailableVersion
  );

  // do a GET for the .bin, e.g. "23.bin" when "version.txt" contains 23
  String binName = String(highestAvailableVersion);
  binName += ".bin";
  respCode = doCloudGet(&http, binName);
  int updateLength = http.getSize();

  // possible improvement: if size is improbably big or small, refuse
  if(respCode > 0 && respCode != 404) { // check response code (-ve on failure)
    Serial.printf(".bin code/size: %d; %d\n\n", respCode, updateLength);
  } else {
    Serial.printf("failed to get .bin! return code is: %d\n", respCode);
    http.end(); // free resources
    return;
  }

  // write the new version of the firmware to flash
  WiFiClient stream = http.getStream();
  Update.onProgress(handleOTAProgress); // print out progress
  if(Update.begin(updateLength)) {
    Serial.printf("starting OTA may take a minute or two...\n");
    Update.writeStream(stream);
    
    if(Update.end()) {
      Serial.printf("update done, now finishing...\n");
      digitalWrite(yellow, LOW);  // Turn off yellow LED
      digitalWrite(green, HIGH);  // Turn on green LED
      delay(3000); // keep green LED on for 1 second before reboot
      Serial.flush();
      
      if(Update.isFinished()) {
        Serial.printf("update successfully finished; rebooting...\n\n");
        // Turn on green LED for successful update
        ESP.restart();
      } else {
        Serial.printf("update didn't finish correctly :(\n");
        Serial.flush();
        digitalWrite(green, LOW);  // Turn off the green light if there's an error
        digitalWrite(red, HIGH);
      }
    } else {
      Serial.printf("an update error occurred, #: %d\n" + Update.getError());
      Serial.flush();
      digitalWrite(green, LOW);  // Turn off green light in case of error
      digitalWrite(red, HIGH);   
    }
  } else {
    Serial.printf("not enough space to start OTA update :(\n");
    Serial.flush();
    digitalWrite(green, LOW);  // Turn off green light in case of error
    digitalWrite(red, HIGH);   //
  }
  stream.flush();
}

// loop
void loop() {
  webServer.handleClient(); // deal with any pending web requests
}

// startup utilities
void startAP() {
  apSSID = String("LA1-");
  apSSID.concat(MAC_ADDRESS);

  if(! WiFi.mode(WIFI_AP_STA))
    dln(startupDBG, "failed to set Wifi mode");
  if(! WiFi.softAP(apSSID.c_str(), "labpassword"))
    dln(startupDBG, "failed to start soft AP");
  printIPs();
}
void printIPs() {
  if(startupDBG) {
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

void initWebServer() { // changed naming conventions to avoid clash with Ex06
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
  GET_HTML(htmlPage, templatePage, repls); // GET_HTML sneakily added to Ex07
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
  GET_HTML(htmlPage, templatePage, repls); // GET_HTML sneakily added to Ex07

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
  GET_HTML(htmlPage, templatePage, repls); // GET_HTML sneakily added to Ex07

  webServer.send(200, "text/html", htmlPage);
}

// void apListForm(String& f) { // utility to create a form for choosing AP
//   const char *checked = " checked";
//   int n = WiFi.scanNetworks();
//   dbg(netDBG, "scan done: ");

//   if (n < 0) {
//     WiFi.disconnect();
//     dln(netDBG, "no networks found");
//     f += "No wifi access points found :-( ";
//     f += "<a href='/'>Back</a><br/><a href='/wifi'>Try again?</a></p>\n";
//     return;
//   }
//   else if(n <= 0) {
//     dln(netDBG, "no networks found");
//     f += "No wifi access points found :-( ";
//     f += "<a href='/'>Back</a><br/><a href='/wifi'>Try again?</a></p>\n";
//   } else {
//     dbg(netDBG, n); dln(netDBG, " networks found");
//     f += "<p>Wifi access points available:</p>\n"
//          "<p><form method='POST' action='wifichz'> ";
//     for(int i = 0; i < n; ++i) {
//       f.concat("<input type='radio' name='ssid' value='");
//       f.concat(WiFi.SSID(i));
//       f.concat("'");
//       f.concat(checked);
//       f.concat(">");
//       f.concat(WiFi.SSID(i));
//       f.concat(" (");
//       f.concat(WiFi.RSSI(i));
//       f.concat(" dBm)");
//       f.concat("<br/>\n");
//       checked = "";
//     }
//     f += "<br/>Pass key: <input type='textarea' name='key'><br/><br/> ";
//     f += "<input type='submit' value='Submit'></form></p>";
//   }
// }
void apListForm(String& f) { // utility to create a form for choosing AP
  const char *checked = " checked";
  int n = WiFi.scanNetworks();
  dbg(netDBG, "scan done: ");

  if (n < 0) {  // Scan failed
    Serial.println("WiFi scan failed, retrying...");
    delay(1000);
    WiFi.disconnect();
    n = WiFi.scanNetworks(); // Retry the scan

    if (n < 0) {  // If it still fails, exit
      dln(netDBG, "no networks found");
      f += "No wifi access points found :-( ";
      f += "<a href='/'>Back</a><br/><a href='/wifi'>Try again?</a></p>\n";
      return;
    }
  }

  if (n == 0) {  // No networks found
    dln(netDBG, "no networks found");
    f += "No wifi access points found :-( ";
    f += "<a href='/'>Back</a><br/><a href='/wifi'>Try again?</a></p>\n";
    return;
  }

  // Networks found, proceed to list them
  dbg(netDBG, n); dln(netDBG, " networks found");
  f += "<p>Wifi access points available:</p>\n"
       "<p><form method='POST' action='wifichz'> ";

  for (int i = 0; i < n; ++i) {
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

// FROM Ex01
void getMAC(char *buf) { // the MAC is 6 bytes, so needs careful conversion...
  uint64_t mac = ESP.getEfuseMac(); // ...to string (high 2, low 4):
  char rev[13];
  sprintf(rev, "%04X%08X", (uint16_t) (mac >> 32), (uint32_t) mac);

  // the byte order in the ESP has to be reversed relative to normal Arduino
  for(int i=0, j=11; i<=10; i+=2, j-=2) {
    buf[i] = rev[j - 1];
    buf[i + 1] = rev[j];
  }
  buf[12] = '\0';
}

// From Ex10
// helper for downloading from cloud firmware server; for experimental
// purposes just use a hard-coded IP address and port (defined above)
int doCloudGet(HTTPClient *http, String fileName) {
  // build up URL from components;
  String url =
    String("http://") + FIRMWARE_SERVER_IP_ADDR + ":" +
    FIRMWARE_SERVER_PORT + "/" + fileName;
  Serial.printf("getting %s\n", url.c_str());

  // make GET request and return the response code
  http->begin(url);
  http->addHeader("User-Agent", "ESP32");
  return http->GET();
}

// callback handler for tracking OTA progress
void handleOTAProgress(size_t done, size_t total) {
  float progress = (float) done / (float) total;

  int barWidth = 70;
  Serial.printf("[");
  int pos = barWidth * progress;
  for(int i = 0; i < barWidth; ++i) {
    if(i < pos)
      Serial.printf("=");
    else if(i == pos)
      Serial.printf(">");
    else
      Serial.printf(" ");
  }
  Serial.printf(
    "] %d %%%c", int(progress * 100.0), (progress == 1.0) ? '\n' : '\r'
  );
}
