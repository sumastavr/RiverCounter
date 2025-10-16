#include <Arduino.h>  //not needed in the arduino ide

#include <nvs_flash.h>

#include <Preferences.h>

// Captive Portal
#include <AsyncTCP.h>  //https://github.com/me-no-dev/AsyncTCP using the latest dev version from @me-no-dev
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>	//https://github.com/me-no-dev/ESPAsyncWebServer using the latest dev version from @me-no-dev
#include <esp_wifi.h>			//Used for mpdu_rx_disable android workaround

#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <SPI.h>

#include <Wire.h>
#include "RTClib.h"
#include <TimeLib.h> // For handling time_t (Unix timestamps)

RTC_PCF8563 rtc;

char daysOfTheWeek[7][12] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

#define I2C_SDA 13
#define I2C_SCL 15

TwoWire I2CBME = TwoWire(0);

Preferences preferences;

// Turn on debug statements to the serial output
#define DEBUG 0

#if DEBUG
#define PRINT(s, x) { Serial.print(F(s)); Serial.print(x); }
#define PRINTS(x) Serial.print(F(x))
#define PRINTX(x) Serial.println(x, HEX)
#else
#define PRINT(s, x)
#define PRINTS(x)
#define PRINTX(x)
#endif

// Define the number of devices we have in the chain and the hardware interface
// NOTE: These pin numbers will probably not work with your hardware and may
// need to be adapted
#define HARDWARE_TYPE MD_MAX72XX::FC16_HW
#define MAX_DEVICES 4

#define DATA_PIN  1
#define CS_PIN    3
#define CLK_PIN   5

// HARDWARE SPI
//MD_Parola P = MD_Parola(HARDWARE_TYPE, CS_PIN, MAX_DEVICES);
// SOFTWARE SPI
MD_Parola P = MD_Parola(HARDWARE_TYPE, DATA_PIN, CLK_PIN, CS_PIN, MAX_DEVICES);

uint8_t scrollSpeed = 40;    // default frame delay value
textEffect_t scrollEffect = PA_SCROLL_LEFT;
textPosition_t scrollAlign = PA_LEFT;
uint16_t scrollPause = 2000; // in milliseconds

// Global message buffers shared by Serial and Scrolling functions
#define	BUF_SIZE	1024
char curMessage[BUF_SIZE] = { "" };
char newMessage[BUF_SIZE] = { "Hello! Enter new message?" };
char nFriendsBuf[BUF_SIZE] = { "" };
bool newMessageAvailable = false;

// Pre reading on the fundamentals of captive portals https://textslashplain.com/2022/06/24/captive-portals/

//const char *ssid = "SierraSiennaCounter";  // FYI The SSID can't have a space in it.
//const char *ssid = "VelinCounter";  // FYI The SSID can't have a space in it.
//const char *ssid = "ReizanCounter";  // FYI The SSID can't have a space in it.
//const char *ssid = "AudreyCounter";  // FYI The SSID can't have a space in it.
//const char *ssid = "NeiraCounter";  // FYI The SSID can't have a space in it.
//const char *ssid = "KiyanKhalifCounter";  // FYI The SSID can't have a space in it.
//const char *ssid = "NayyaAllieCounter";  // FYI The SSID can't have a space in it.
const char *ssid = "ZabrielAgeCounter";  // FYI The SSID can't have a space in it.
const char * password = "zabrielriver"; //Atleast 8 chars


//const char *password = NULL;  // no password

#define MAX_CLIENTS 4	// ESP32 supports up to 10 but I have not tested it yet
#define WIFI_CHANNEL 6	// 2.4ghz channel 6 https://en.wikipedia.org/wiki/List_of_WLAN_channels#2.4_GHz_(802.11b/g/n/ax)

const IPAddress localIP(4, 3, 2, 1);		   // the IP address the web server, Samsung requires the IP to be in public space
const IPAddress gatewayIP(4, 3, 2, 1);		   // IP address of the network should be the same as the local IP for captive portals
const IPAddress subnetMask(255, 255, 255, 0);  // no need to change: https://avinetworks.com/glossary/subnet-mask/

const String localIPURL = "http://4.3.2.1";	 // a string version of the local IP with http, used for redirecting clients to your webpage

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html><head>
  <title>Sumasta Gift</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  </head><body>
  <h3><center>My Age Counter</center></h3>
  <center>Zabriel 1st Bday Present 19-09-2025</center>
  <br>
  <center>Configure the names of your childs and date of birth below.</center>
  <form action="/get">

    <br>
    <center>First Child Name: <input type="text" name="babyname_1" ></center>
    <br>
    <center>First Child Birth Year (>2000): <input type="text" name="birthyear_1"></center>
    <br>
    <center>First Child Birth Month (1-12): <input type="text" name="birthmonth_1"> </center>
    <br>
    <center>First Child Birth Date (1-31): <input type="text" name="birthdate_1"> </center>
    <br>

    <br>
    <center>Second Child Name: <input type="text" name="babyname_2" ></center>
    <br>
    <center>Second Child Birth Year (>2000): <input type="text" name="birthyear_2"></center>
    <br>
    <center>Second Child Birth Month (1-12): <input type="text" name="birthmonth_2"> </center>
    <br>
    <center>Second Child Birth Date (1-31): <input type="text" name="birthdate_2"> </center>
    <br>

    <br>
    <center>Third Child Name: <input type="text" name="babyname_3" ></center>
    <br>
    <center>Third Child Birth Year (>2000): <input type="text" name="birthyear_3"></center>
    <br>
    <center>Third Child Birth Month (1-12): <input type="text" name="birthmonth_3"> </center>
    <br>
    <center>Third Child Birth Date (1-31): <input type="text" name="birthdate_3"> </center>
    <br>

    <center>To undo the child's detail, set the birthyear to 1970</center>
    <br>

    <center>Input Custom Message: <input type="text" name="customtext"> </center>
    <br>
    <center>Display Brightness(1-10): <input type="text" name="brightness"> </center>
    <br>
    <center>Display Scroll-Speed(1-100): <input type="text" name="scrollspeed"> </center>
    <br>
  
    <center><input type="submit" value="Submit"></center>
  </form>

  <h4><center>River Zaynbriel</center></h4>
  <center><img src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAANwAAAAfCAYAAACMJqObAAAAAXNSR0IArs4c6QAAAARnQU1BAACxjwv8YQUAAAAJcEhZcwAALiMAAC4jAXilP3YAAA89SURBVHhe7VwLcFTVGT7n3N08NgGCjRAsNGIx7GaToIJYH2hFVPAxKpWKj46KonZw6LRYpIqvqlgctb46th0FsT5aH+20vma04gBOBVvUPDa7gQAFdBCCFiHP3XvP3+/sHpBk793shrtJMPkmN3v+/9w9997/df7zuMtZMngweGwVY57LSbKpjNGx4BUqfrzWJXDBzpOSJnDGH9CsJFiSjm9oaKjVZCYQgYD/OdzwbE13RR1uYHJ9fX1U044oLy/PYcw8DU2eyYhP5pAHMTYCVbk4eiQTYvy+cDh8tyZToqysrNjj4edyEqcTo+PBKsVFi1Qd7mMP52wL9PQxyDWmlO9u2LBht6rrCaqqqgpisdhMtH8RJ5pEnJWA7UnUugPou9rwek+vqalp0axusXXM2Bc4E5dpsivax2wfXcTZKlPTriEYDI4hy5rOOT+VcYJP8O8R0VBUSdjBV6A34YE+Rt1q02TvwFb3Jb7pjE4GU1FRMVKa5v3gXo2LuCroroDRzeCmWcU8xlLNSkLMtCbAgGo0mQlEMDD+eTjV5ZruBBhqHR59YiqHU8ZnRqOXwugWC86PAUskalwAsV+HwuG7NGULv99fJgSbx4nNYZwXgNWdc8MfqQX3+3vOjcdDodB2zU8HRjA4/jyS/DHo/WjQPQok6YCIVXu83lMzc7jvvwQd2AdPYu2jt393iIsOxwOBQDkaXgCFXwnZexUvUeUImBT7kiQ9FDXNZY2NjU0JdjIOGBEi+Tgyzfe44HOy7Wz9HOjhy040zdhqyOEZKHoceO45WzcoLS3NK/f75xmC/wu9wXwoPN3sAqfzQvy7hUnro6DfP3vixInKWFLijDPO8ASDgV8wEi/jeceClTVn6+8YP378EPjBnYKzD6H3ayFPZDdpyp6xYvjOA7k53nUIlueDNuI1XRA3JJW2oIt8jQkeBDlgBQ4IGOpljIy3IYQTIAlboWULcBBfoc/3FBT9GMjvJLg9AOcl0OWz7a2tS0ePHp2vuXbgTU1fXMUk3YdyXoI1MIGMZoRhsFfhB3eAHJLgZgzlO2PhsC8HA4FFdgEv7nBej1AXqVTlgQxE+llIyZah2HNj7zmM9raWP0BlSOddcfRctDV/2JDC36Fs2x5Sp3EYl/5WR/IBiwmlpUVWLPoaxolngzxk2SNT8EH297S2Nt8OslN2JCoqyvzIq3+K8kDu2ZTxTSHJlkNYqXqErEBFwvJy/yNQwVUg3dSDAe1fixR1CcpJ7cISFuB54xMwAxUqpY75fE9DTqeBdFX2SO8Xo6e7FuUD7Qppiqsg9G5z/W8zkLeXIJV4AT1LrzsbwNvamudwYjdr2n1wdgtS5Us0FYcaRoB/jSYHKkRT087bofeZmnYV8CsEPPZIMFg2SbMYLw/4P0LFiZruCsmIIvjSDmJcap4rEMK4jaLRqX09S6mm/TnJFyCdS3V1TyDR5kf41NPClIvoNhkF+3HRQbOUlRipW4Kvgg5GxutSgIj+h/vehhI+FfgR+FcKgxmWoJ2B+9timtbk/csGeO5ZCDIvxyttgGvtxTPUIMVu0yyXQJtaWtp+vnXr1nbN6BbZmqX0+/0nGIJ/gGJ3gRbiYLs5p8+I+B7GyUCALIZMIfv4DHJKEMmP2ztiUzdv3vw1Dwb8+2BsaibMDmth9BdCSV+irKY+XUWwrGxhXztcZSBwOqLKu5CB4zgG0jYhWDWN7WTYHZakUyKRiFoPU7NdR0GR6/Cd0fHarvjG4QRSyRUwbJVKpsI+YvSEYVjPIOPdWVNT06qYcJoCKeVRMMafoVG1lJNS+YgKD4TDYTWuIKQ6v0YgVWN3O5Ak65IRI0a9uWqV++tbmSIbDqdmgwt8eX/nXJyjWbaA7nfBjh5E8ZX8/Pzd69evVwGIjxs3rtDr9Y7hRLdywWeBl2rSyYL+rquvj6wQKZwNz0Kf6IjourP1B6j83SJalNLZICw4xD0oqJnDtADDV/LqVmbBYHAszrpAk7ZQkVXgHChrcW3txs16/SrePgJGM5x8Q304PB8ZyCyc/FX8Sw5ATzgbhlKsijAktYBrD6J9OTkd8LW+d7ZsoaCgwA8xTNGkExqEJc+GnB/BsQ3OpgKdkr1sbGzci+AVqo9ErkEgmwuZpdpEYeBbt6oZYwHBxzTTDmVQkNpR8a3Ejh07xiDKH8iv7QDXeRy90RLIyeXUStm1dRac0zEdxDVbuJSzasPh1YpMcG1hQflvowu7IpU+MXIvzcnJmYiiasvxPFQWmGauWiL61oKTdR1k75hKItDt4qZ1cV0iw0olewnZP4/U+2bI3jFA4VpjiwoLJ6uUciMotbhrB7V74XWcvoZwh5rXPSSLQrk7SIgaRIZN4NjecF+nlNyyLmSGeAUs29kpCL023+ebiMgWK/f7F6mFTV3VFZ1SSowNRgnOVEo5Jl7bFTqlhOzfg+ynam5XIHDKhfX1DQ9rOi0EAoG7ce07UbSfcSN6MRSOXBkIjL9JcPGU5iYBxtOEFv6IohpOpAWM8okEfY1/jUh1P3Xa6rQBQdzTQdMFyW+yqxRbCwTxeUj9TtZkJ6gAA31eT1wm7LPrTEOXdoUU6y44omCHGe34hAuhti3ag9j10NEzmkoHsDn/X6BPx7kA5Ol3qm0sy6GgbMxWSRhsB4SxCuW7EQX+rXjxGo2+djgm5aNwIrUkkgTcO3yI5sCJnlO02w43ZN++3+wdUrgT59gussKQtnu8OZOQQu7SrLSgZ1w3oGi/eEvU2NzaVomU6hicp/appjD1HgG3Hh/z7kbAeNgwcpbV1tbqSZ4EPh9VViy91lqkwWrLXLdA5LAPHhrQJ/7SA7foxnOH5b7PSa6Dc6hJp2RI2lg8cmR5pil1RVlZFXkMNQljr1NJq1VK+RrKrs5AamCcy/JheNOh0XfKy/239rv0lHO1GdgB1A7Z/FMTrqNl+PBRMErHsSMX9EGmzqaAjOILWF+q+y4cOtRbjPMiMFM1s+o28FjxZaZRnIkHpRlbiQBUkahKoIUkxpA4T52bxqG/5oiu56c6VHxBp6g2NjjOXeDMl3oyfm2XsgGNO+5hxdA+KEzTfBflTxKsLIGzoVDuvbler9oh73ZE7RFaWloQEGiUJpMAzXyJlGiHJl0H5D4MDu0oCyL+H3zgNnpwSFqDTyfkRKOGms2UiLJLVW+UYGcFalLuOATdt7o6Xd/CMwT35bT2bEEuIXzayzbF0djYGMVYLp7l2IKLI9SJKg2ZjP5uJSJTt2sKhwgV2OYguj6riGAgsBC36phSMm4eFwptrNZUJug2pczP953U1tragLBnO3UPQ6ypD0cmaNL1lJK4+SYj4wPdGySBSKpAqBSfMdDmePyfoclOwHPtgQ5OUzNsapZ2966dK/CFK3R11oDrVg8d1nzy2rWftW0oGXdknpfW4j7TSildhcVvOGeo53Po5w1QcfvvAjUSfYMYbdZ0hhBTYFNqYsoWBy4II5lpCL4cRefpYjdA9EXMkpVquQFp5jzO+JO6JhlcTg2FGt7XVCY4ZIeTxKphlMdp0nWHQxR9C2OoNU4Oly0c7HCKnjChtCjWkf8inm06SDsDdA0w4geRyS6CwxX3Y4fLKg6kNDCWv2HcMF1FIpBpD0IzBuclhmEsUCWkTZ8lmPbgxE7QxUFkCdXVW/cwIX4MjT8KstsXKA8JxK6urKwc0Hs3Dx5DUF1d5ENvTu4PIRi1kPcpeGrRuw1OGMvkUG2pBp2AyD6jqqrKh2I9zndcbkAknqHSHk0OIktAit8cCod/iYzgJOjmT9D9NrD34jPaVbfdHCmXjtCjjZSx2LkFiOwg7b5vf3QzqWf7HaeDUzYmCNOGY5ca3/pSUDBaCKvINLkXN5tW96u8QwoxCYpbCgHbbndBW3uE4fGjPmqZ5nqkderFx2RA4ZLxaUh/Uk0C2GEwpXSAkv3BKaUd1LthUraXmKbw4fy0J7kMg/K4FHcxwU/XrCQgrVz2XH7BTcVNe9TrYOm9g0fsHoPzaZrqjLiNyGnERVrrxJYhN12Qlzexr1LKrF0QBr8EBv8rTXYClGh6vLJs+PBR25t27fwzjO5HusoGFOqImmemem3dBoMO54B0HO5QoNYBGclNeC6VwSRBSrkyHGlQ752l3dO4vZcyEAic1+djOLdhEVezPE6ppTBNjxFf6+Dyac1zAA/meD1vVVRU+DVjEP0YSE93wYo7LXQfDAQ49YJnrxt6fwHHIHa4LrsCy7J4fAe74C9Cqk5vkbcjpTy2trZWTZqI8oBfRfpTElX2gOfuFYyekEy86m1p+W/R0Uc366okNDU1qdXNFVCubVQ8THo4id6op+MNdAjcNpju7+F8Pt+WaDTq6kYEtJ0jTfMaLSd7pyL6RygcuUhTaaHXeziMRWEjTp1Fd3CUvYJ6H26nLrsGXFBtCk3xuxC0VRje4/dv+YEAzoLxvZ3C+A4ASlW75ZWzRUE4GyTnxWjPdl3xcHA4jHUWYNisdgFlDEF0PtSuflohCcrh8GxThBCzkfrN1WxXgGdRO5eK8Ok80UXsjlA4rH5DJW30psPh/k1E6xstJt7TrIwgmFSTT/M0mQQeLA/01JN7DFzwzSOPHHHxQdtn1HthT3LGb0I56+nG4eBwuIGrQ3ofZ6ZI9XLpQQ43F+fM1+xeAa4dQ2ZTVVdXF9GstNDLDhdD/zQzFIqo+owBO74fdnybJpOQtTFcChC35BNd9qrB/sRiohTbYgZx+IPz9e3t7Vs0NSDR6w6HCPJOcUlJUneNwfZXUMhM1PdkK9cg+jlUz4GAurixsbFDswYketXhIPDNXtO6zmknNpxum8ebc45KOUH2eqo7iKyBkGYtQYq+UtMDFr3lcOpF1nr0YBdWb9z4uebZQr2SgvGV2mq0EGQma2+D6IdA1GzDv/vyfL77E+TARvYdjqiZSVpuEZuGHqxec1NC/XZEKBx+CIP7U6EhtU63GylJ2oPiQfQ94voiauRcXAZnu1e9Na+rBjTUNG5HFo6v4SjrEc/u5ZLODEUiN0QikYzfLUMKsrG+PjzXtOSJjIsrGMknocp1aH8XDvWCqN21uz3Qjv7Bl/heQdtzOOoS5yRAnEy78/YfQohOSxR4fse2VVvqfNu6/YdIb6uSHbhlObfNWPxeORzCtv7QjjZceDuu8VcEy58gyP4gFAq9fqjOhnvF+E+i/eQDks54TMh5CvngkLLnPwnJiaeQK3X8Hwe1l4zzGqwJAAAAAElFTkSuQmCC"></center>
  </body></html>)rawliteral";

/*
const char index_html[] PROGMEM = R"=====(
  <!DOCTYPE html> <html>
    <head>
      <title>ESP32 Captive Portal</title>
      <style>
        body {background-color:#06cc13;}
        h1 {color: white;}
        h2 {color: white;}
      </style>
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
    </head>
    <body>
      <h1>Hello World!</h1>
      <h2>This is a captive portal example. All requests will be redirected here </h2>
    </body>
  </html>
)=====";
*/


String user_name;
String message;
String contact;
String proficiency;
bool name_received = false;
bool proficiency_received = false;

DNSServer dnsServer;
AsyncWebServer server(80);

void setUpDNSServer(DNSServer &dnsServer, const IPAddress &localIP) {
// Define the DNS interval in milliseconds between processing DNS requests
#define DNS_INTERVAL 30

	// Set the TTL for DNS response and start the DNS server
	dnsServer.setTTL(3600);
	dnsServer.start(53, "*", localIP);
}

void startSoftAccessPoint(const char *ssid, const char *password, const IPAddress &localIP, const IPAddress &gatewayIP) {
// Define the maximum number of clients that can connect to the server
#define MAX_CLIENTS 4
// Define the WiFi channel to be used (channel 6 in this case)
#define WIFI_CHANNEL 6

	// Set the WiFi mode to access point and station
	WiFi.mode(WIFI_MODE_AP);

	// Define the subnet mask for the WiFi network
	const IPAddress subnetMask(255, 255, 255, 0);

	// Configure the soft access point with a specific IP and subnet mask
	WiFi.softAPConfig(localIP, gatewayIP, subnetMask);

	// Start the soft access point with the given ssid, password, channel, max number of clients
	WiFi.softAP(ssid, password, WIFI_CHANNEL, 0, MAX_CLIENTS);

	// Disable AMPDU RX on the ESP32 WiFi to fix a bug on Android
	esp_wifi_stop();
	esp_wifi_deinit();
	wifi_init_config_t my_config = WIFI_INIT_CONFIG_DEFAULT();
	my_config.ampdu_rx_enable = false;
	esp_wifi_init(&my_config);
	esp_wifi_start();
	vTaskDelay(100 / portTICK_PERIOD_MS);  // Add a small delay
}

void setUpWebserver(AsyncWebServer &server, const IPAddress &localIP) {
	//======================== Webserver ========================
	// WARNING IOS (and maybe macos) WILL NOT POP UP IF IT CONTAINS THE WORD "Success" https://www.esp8266.com/viewtopic.php?f=34&t=4398
	// SAFARI (IOS) IS STUPID, G-ZIPPED FILES CAN'T END IN .GZ https://github.com/homieiot/homie-esp8266/issues/476 this is fixed by the webserver serve static function.
	// SAFARI (IOS) there is a 128KB limit to the size of the HTML. The HTML can reference external resources/images that bring the total over 128KB
	// SAFARI (IOS) popup browser has some severe limitations (javascript disabled, cookies disabled)

	// Required
	server.on("/connecttest.txt", [](AsyncWebServerRequest *request) { request->redirect("http://logout.net"); });	// windows 11 captive portal workaround
	server.on("/wpad.dat", [](AsyncWebServerRequest *request) { request->send(404); });								// Honestly don't understand what this is but a 404 stops win 10 keep calling this repeatedly and panicking the esp32 :)

	// Background responses: Probably not all are Required, but some are. Others might speed things up?
	// A Tier (commonly used by modern systems)
	server.on("/generate_204", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });		   // android captive portal redirect
	server.on("/redirect", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });			   // microsoft redirect
	server.on("/hotspot-detect.html", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });  // apple call home
	server.on("/canonical.html", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });	   // firefox captive portal call home
	server.on("/success.txt", [](AsyncWebServerRequest *request) { request->send(200); });					   // firefox captive portal call home
	server.on("/ncsi.txt", [](AsyncWebServerRequest *request) { request->redirect(localIPURL); });			   // windows call home

	// B Tier (uncommon)
	//  server.on("/chrome-variations/seed",[](AsyncWebServerRequest *request){request->send(200);}); //chrome captive portal call home
	//  server.on("/service/update2/json",[](AsyncWebServerRequest *request){request->send(200);}); //firefox?
	//  server.on("/chat",[](AsyncWebServerRequest *request){request->send(404);}); //No stop asking Whatsapp, there is no internet connection
	//  server.on("/startpage",[](AsyncWebServerRequest *request){request->redirect(localIPURL);});

	// return 404 to webpage icon
	server.on("/favicon.ico", [](AsyncWebServerRequest *request) { request->send(404); });	// webpage icon

	// Serve Basic HTML Page
	server.on("/", HTTP_ANY, [](AsyncWebServerRequest *request) {
		AsyncWebServerResponse *response = request->beginResponse(200, "text/html", index_html);
		response->addHeader("Cache-Control", "public,max-age=31536000");  // save this file to cache for 1 year (unless you refresh)
		request->send(response);
		Serial.println("Served Basic HTML Page");
	});

    server.on("/get", HTTP_GET, [] (AsyncWebServerRequest *request) {
      String inputMessage;
      String inputParam;
  
      if (request->hasParam("babyname_1")) {
        inputMessage = request->getParam("babyname_1")->value();
        inputParam = "babyname_1";
        if (inputMessage.length()>0){
        preferences.putString("babyName_1",inputMessage);
        Serial.print("Baby Name 1: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("birthyear_1")) {
        inputMessage = request->getParam("birthyear_1")->value();
        inputParam = "birthyear_1";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthYear_1",inputMessage.toInt());
        Serial.print("birthyear_1: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("birthmonth_1")) {
        inputMessage = request->getParam("birthmonth_1")->value();
        inputParam = "birthmonth_1";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthMonth_1",inputMessage.toInt());
        Serial.print("birthmonth_1: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("birthdate_1")) {
        inputMessage = request->getParam("birthdate_1")->value();
        inputParam = "birthdate_1";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthDate_1",inputMessage.toInt());
        Serial.print("birthdate_1: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("babyname_2")) {
        inputMessage = request->getParam("babyname_2")->value();
        inputParam = "babyname_2";
        if (inputMessage.length()>0){
        preferences.putString("babyName_2",inputMessage);
        Serial.print("babyname_2: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("birthyear_2")) {
        inputMessage = request->getParam("birthyear_2")->value();
        inputParam = "birthyear_2";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthYear_2",inputMessage.toInt());
        Serial.print("birthyear_2: ");
        Serial.println(inputMessage.toInt());
        }
        name_received = true;
      }

      if (request->hasParam("birthmonth_2")) {
        inputMessage = request->getParam("birthmonth_2")->value();
        inputParam = "birthmonth_2";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthMonth_2",inputMessage.toInt());
        Serial.print("birthmonth_2: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("birthdate_2")) {
        inputMessage = request->getParam("birthdate_2")->value();
        inputParam = "birthdate_2";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthDate_2",inputMessage.toInt());
        Serial.print("birthdate_2: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("babyname_3")) {
        inputMessage = request->getParam("babyname_3")->value();
        inputParam = "babyname_3";
        if (inputMessage.length()>0){
        preferences.putString("babyName_3",inputMessage);
        Serial.print("babyname_3: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("birthyear_3")) {
        inputMessage = request->getParam("birthyear_3")->value();
        inputParam = "birthyear_3";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthYear_3",inputMessage.toInt());
        Serial.print("birthyear_3: ");
        Serial.println(inputMessage.toInt());
        }
        name_received = true;
      }

      if (request->hasParam("birthmonth_3")) {
        inputMessage = request->getParam("birthmonth_3")->value();
        inputParam = "birthmonth_3";
        if (inputMessage.toInt()>0){
        preferences.putInt("birthMonth_3",inputMessage.toInt());
        Serial.print("birthmonth_3: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("birthdate_3")) {
        inputMessage = request->getParam("birthdate_3")->value();
        inputParam = "birthdate_3";
        if (inputMessage.toInt()>0){
          preferences.putInt("birthDate_3",inputMessage.toInt());
          Serial.print("birthdate_3: ");
          Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("scrollspeed")) {
        inputMessage = request->getParam("scrollspeed")->value();
        inputParam = "scrollspeed";
        if (inputMessage.toInt()>0){
          preferences.putInt("scrollspeed",inputMessage.toInt());
          Serial.print("scrollspeed: ");
          P.setSpeed(inputMessage.toInt());
          Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("brightness")) {
        inputMessage = request->getParam("brightness")->value();
        inputParam = "brightness";
        if (inputMessage.toInt()>0){
          preferences.putInt("brightness",inputMessage.toInt());
          Serial.print("brightness: ");
          P.setIntensity(inputMessage.toInt());
          Serial.println(inputMessage);
        }
        name_received = true;
      }

      if (request->hasParam("customtext")) {
        inputMessage = request->getParam("customtext")->value();
        inputParam = "customtext";
        if (inputMessage.length()>0){
        preferences.putString("customtext",inputMessage);
        Serial.print("customtext: ");
        Serial.println(inputMessage);
        }
        name_received = true;
      }


      request->send(200, "text/html", "<h3> Thank you! Your details and messages have been saved.</h3> <br> <h3><a href=\"/\">Return to Home Page</a></h2>");
  });

	// the catch all
	server.onNotFound([](AsyncWebServerRequest *request) {
		request->redirect(localIPURL);
		Serial.print("onnotfound ");
		Serial.print(request->host());	// This gives some insight into whatever was being requested on the serial monitor
		Serial.print(" ");
		Serial.print(request->url());
		Serial.print(" sent redirect to " + localIPURL + "\n");
	});
}

void readSerial(void)
{
  static char *cp = newMessage;

  while (Serial.available())
  {
    *cp = (char)Serial.read();
    if ((*cp == '\n') || (cp - newMessage >= BUF_SIZE-2)) // end of message character or full buffer
    {
      *cp = '\0'; // end the string
      // restart the index for next filling spree and flag we have a message waiting
      cp = newMessage;
      newMessageAvailable = true;
    }
    else  // move char pointer to next position
      cp++;
  }
}

void showDate(const char* txt, const DateTime& dt) {
  Serial.print(txt);
  Serial.print(' ');
  Serial.print(dt.year(), DEC);
  Serial.print('/');
  Serial.print(dt.month(), DEC);
  Serial.print('/');
  Serial.print(dt.day(), DEC);
  Serial.print(' ');
  Serial.print(dt.hour(), DEC);
  Serial.print(':');
  Serial.print(dt.minute(), DEC);
  Serial.print(':');
  Serial.print(dt.second(), DEC);

  Serial.print(" = ");
  Serial.print(dt.unixtime());
  Serial.print("s / ");
  Serial.print(dt.unixtime() / 86400L);
  Serial.print("d since 1970");

  Serial.println();
}

void showTimeSpan(const char* txt, const TimeSpan& ts) {
  Serial.print(txt);
  Serial.print(" ");
  Serial.print(ts.days(), DEC);
  Serial.print(" days ");
  Serial.print(ts.hours(), DEC);
  Serial.print(" hours ");
  Serial.print(ts.minutes(), DEC);
  Serial.print(" minutes ");
  Serial.print(ts.seconds(), DEC);
  Serial.print(" seconds (");
  Serial.print(ts.totalseconds(), DEC);
  Serial.print(" total seconds)");
  Serial.println();
}

// Helper function to get days in a month (TimeLib's daysInMonth() is similar)
int daysInMonth(int month, int year) {
  if (month == 2) {
    if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
      return 29; // Leap year February
    } else {
      return 28; // Non-leap year February
    }
  } else if (month == 4 || month == 6 || month == 9 || month == 11) {
    return 30; // April, June, Sept, Nov
  } else {
    return 31; // Jan, Mar, May, Jul, Aug, Oct, Dec
  }
}

int totalFriends=0;
int counterFriendsDisplay=0;
bool displayMessageFlag=false;

void setup() {

  // format flash uncomment below
  //nvs_flash_erase(); // erase the NVS partition and...
  //nvs_flash_init(); // initialize the NVS partition.
  //while(true);
  
	// Set the transmit buffer size for the Serial object and start it with a baud rate of 115200.
	Serial.setTxBufferSize(1024);
	Serial.begin(115200);

  delay(1000);


	// Print a welcome message to the Serial port.
	Serial.println("\n\nCaptive Test, V0.5.0 compiled " __DATE__ " " __TIME__ " by CD_FER");  //__DATE__ is provided by the platformio ide
	Serial.printf("%s-%d\n\r", ESP.getChipModel(), ESP.getChipRevision());

	startSoftAccessPoint(ssid, password, localIP, gatewayIP);

	setUpDNSServer(dnsServer, localIP);

	setUpWebserver(server, localIP);
	server.begin();

	Serial.print("\n");
	Serial.print("Startup Time:");	// should be somewhere between 270-350 for Generic ESP32 (D0WDQ6 chip, can have a higher startup time on first boot)
	Serial.println(millis());
	Serial.print("\n");

  preferences.begin("messages", false);

  String bootmessage = preferences.getString("banner", "           Hello         ");
  totalFriends = preferences.getInt("nFriends",0);
  
  bootmessage="HEllo";

  Serial.print("Total Friends:");
  Serial.println(totalFriends);

  //String startMessage="Dear Willy & Family, Congrats for completing and defending the Phd thesis. Enjoy the life back in Jogja and see you all soon!           -Dea & Ipung           ";
  //String startMessage="Dear Audrey, thank you for the present for my first birthday         -Zabriel River           ";
  String startMessage="Zabriel River Counter          ";
  
  startMessage.toCharArray(newMessage, startMessage.length() + 1);

  /*
  preferences.putString("babyName_1","River");
  preferences.putInt("birthYear_1",2024);
  preferences.putInt("birthMonth_1",9);
  preferences.putInt("birthDate_1",19);

  preferences.putString("babyName_2","Allie");
  preferences.putInt("birthYear_2",1970);
  preferences.putInt("birthMonth_2",6);
  preferences.putInt("birthDate_2",21);

  preferences.putString("babyName_3","test");
  preferences.putInt("birthYear_3",1970);
  preferences.putInt("birthMonth_3",6);
  preferences.putInt("birthDate_3",23);
  */

  for (int i=0;i<totalFriends;i++){

    Serial.println("A");
    String nFriends=String(i);
    nFriends.toCharArray(nFriendsBuf, nFriends.length() + 1);

    Serial.println(i);

    Serial.print("Friend ID: ");
    Serial.println(preferences.getString(nFriendsBuf)); 

    nFriends+="_msg";
    nFriends.toCharArray(nFriendsBuf, nFriends.length() + 1);
    Serial.print("Friend message: ");
    Serial.println(preferences.getString(nFriendsBuf));


    nFriends+="_ctc";
    nFriends.toCharArray(nFriendsBuf, nFriends.length() + 1);
    Serial.print("Friend Contact: ");
    Serial.println(preferences.getString(nFriendsBuf));

    Serial.println();

  }

  Serial.println("B");
  bootmessage.toCharArray(curMessage, bootmessage.length() + 1);
  
  strcpy(curMessage, newMessage);

  P.begin();
  
  P.displayText(curMessage, scrollAlign, scrollSpeed, scrollPause, scrollEffect, scrollEffect);
  P.setSpeed(preferences.getInt("scrollspeed",64));
  P.setIntensity(preferences.getInt("brightness",5));

  I2CBME.begin(I2C_SDA, I2C_SCL, 100000);

  if (! rtc.begin(&I2CBME)) {
    Serial.println("Couldn't find RTC");
    Serial.flush();
    while (1) delay(10);
  }

  //rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  if (rtc.lostPower()) {
    Serial.println("RTC is NOT initialized, let's set the time!");
    // When time needs to be set on a new device, or after a power loss, the
    // following line sets the RTC to the date & time this sketch was compiled
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    // This line sets the RTC with an explicit date & time, for example to set
    // January 21, 2014 at 3am you would call:
    // rtc.adjust(DateTime(2014, 1, 21, 3, 0, 0));
    //
    // Note: allow 2 seconds after inserting battery or applying external power
    // without battery before calling adjust(). This gives the PCF8523's
    // crystal oscillator time to stabilize. If you call adjust() very quickly
    // after the RTC is powered, lostPower() may still return true.
  }

    // When time needs to be re-set on a previously configured device, the
  // following line sets the RTC to the date & time this sketch was compiled
  // rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  // This line sets the RTC with an explicit date & time, for example to set
  // January 21, 2014 at 3am you would call:
  // rtc.adjust(DateTime(2014, 1, 21, 3, 0, 0));

  // When the RTC was stopped and stays connected to the battery, it has
  // to be restarted by clearing the STOP bit. Let's do this to ensure
  // the RTC is running.
  rtc.start();

  DateTime now = rtc.now();

  Serial.print(now.year(), DEC);
  Serial.print('/');
  Serial.print(now.month(), DEC);
  Serial.print('/');
  Serial.print(now.day(), DEC);
  Serial.print(" (");
  Serial.print(daysOfTheWeek[now.dayOfTheWeek()]);
  Serial.print(") ");
  Serial.print(now.hour(), DEC);
  Serial.print(':');
  Serial.print(now.minute(), DEC);
  Serial.print(':');
  Serial.print(now.second(), DEC);
  Serial.println();

  /*
  Serial.print(" since midnight 1/1/1970 = ");
  Serial.print(now.unixtime());
  Serial.print("s = ");
  Serial.print(now.unixtime() / 86400L);
  Serial.println("d");
  */

  DateTime dt2 (2024, 9, 19, 9, 0, 0);
  showDate("dt2", dt2);

  TimeSpan ts1 = now-dt2;
  showTimeSpan("River Age", ts1);

  /*

  // calculate a date which is 7 days, 12 hours and 30 seconds into the future
  DateTime future (now + TimeSpan(7,12,30,6));

  Serial.print(" now + 7d + 12h + 30m + 6s: ");
  Serial.print(future.year(), DEC);
  Serial.print('/');
  Serial.print(future.month(), DEC);
  Serial.print('/');
  Serial.print(future.day(), DEC);
  Serial.print(' ');
  Serial.print(future.hour(), DEC);
  Serial.print(':');
  Serial.print(future.minute(), DEC);
  Serial.print(':');
  Serial.print(future.second(), DEC);
  Serial.println();

  Serial.println();
  */

 

}

void loop() {

	dnsServer.processNextRequest();	 // I call this atleast every 10ms in my other projects (can be higher but I haven't tested it for stability)
	
  //delay(DNS_INTERVAL);			 // seems to help with stability, if you are doing other things in the loop this may not be needed
   
   if(name_received){
      //Serial.print("Hello ");Serial.println(user_name);

      if (user_name=="sumasta"){
        Serial.println("BINGGO!");
        message="          "+message+"            ";

        preferences.putString("banner",message);

        P.setSpeed(contact.toInt());

      }else{

        name_received = false;
        /*
        Serial.println("We'll wait for the next client now");

        //preferences.putString("name",user_name);
        newMessageAvailable = false;

        totalFriends++;
        String nFriends=String(totalFriends);
        nFriends.toCharArray(nFriendsBuf, nFriends.length() + 1);
        preferences.putInt("nFriends",totalFriends); // copy total number friends to eeprom
        
        Serial.print("Friends Counter: ");
        Serial.println(preferences.getInt("nFriends"));

        preferences.putString(nFriendsBuf,user_name); // copy the name of the friends with the number as the key

        nFriends+="_msg";
        nFriends.toCharArray(nFriendsBuf, nFriends.length() + 1);
        preferences.putString(nFriendsBuf,message);

        nFriends+="_ctc";
        nFriends.toCharArray(nFriendsBuf, nFriends.length() + 1);
        preferences.putString(nFriendsBuf,contact);

        String displayMessage="          ";
        displayMessage+=message;
        displayMessage+="  -";
        displayMessage+=user_name;
        displayMessage+=" (";
        displayMessage+=contact;
        displayMessage+=")              ";

        displayMessage.toCharArray(newMessage, displayMessage.length() + 1);
        strcpy(curMessage, newMessage);
        */

       String displayMessage=preferences.getString("customtext","");
       displayMessage+="            ";
      displayMessage.toCharArray(newMessage, displayMessage.length() + 1);
      strcpy(curMessage, newMessage);

        P.displayReset();
      }
      name_received=false;
   }

  if (P.displayAnimate()){
    String displayMessage="          ";
    if(displayMessageFlag==true){

      displayMessage=preferences.getString("customtext","");
      displayMessage+="            ";

      displayMessage.toCharArray(newMessage, displayMessage.length() + 1);
      strcpy(curMessage, newMessage);

      displayMessageFlag=false;

    }else{
      DateTime now = rtc.now();
      char currentAge[200];
      
       // Define a past or future date for comparison
        DateTime startDate(preferences.getInt("birthYear_1"), preferences.getInt("birthMonth_1"), preferences.getInt("birthDate_1"), 0, 0, 0); // January 15, 2023, 10:30:00

        bool bdayPassed=true;
        if (preferences.getInt("birthMonth_1")>now.month()){
          bdayPassed=false;
        }else if (preferences.getInt("birthMonth_1")==now.month()){
          if (preferences.getInt("birthDate_1")>now.day()){
            bdayPassed=false;
          }
        }
        int offset=1;
        if (bdayPassed){
          offset=1;
        } else{
          offset=0;
        }

        DateTime nextBday (now.year()+offset, preferences.getInt("birthMonth_1"), preferences.getInt("birthDate_1"), 0, 0, 0);

        //showDate("dt2", dt2);
        // --- Calculate Year, Month, Day, Hour, Minute, Second difference ---
        // We'll use the more accurate calendar-aware method.
        // Make sure 'endDate' is later than 'startDate' for the calculation to make sense.
        DateTime endDate = now; // Use 'today' for the end date
        //DateTime endDate(2025, 9, 18, 9, 0, 0);

        // Temporarily swap if start date is actually after end date
        if (startDate.unixtime() > endDate.unixtime()) {
            DateTime temp = startDate;
            startDate = endDate;
            endDate = temp;
            Serial.println("Note: Start and End dates swapped for calculation.");
        }

        int years = 0;
        int months = 0;
        int days = 0;
        int hours = 0;
        int minutes = 0;
        int seconds = 0;

        // Initial values
        int d1 = startDate.day();
        int m1 = startDate.month();
        int y1 = startDate.year();
        int h1 = startDate.hour();
        int min1 = startDate.minute();
        int s1 = startDate.second();

        int d2 = endDate.day();
        int m2 = endDate.month();
        int y2 = endDate.year();
        int h2 = endDate.hour();
        int min2 = endDate.minute();
        int s2 = endDate.second();

        // 1. Calculate Seconds, Minutes, Hours
        seconds = s2 - s1;
        minutes = min2 - min1;
        hours = h2 - h1;

        if (seconds < 0) {
          seconds += 60;
          minutes--;
        }
        if (minutes < 0) {
          minutes += 60;
          hours--;
        }
        if (hours < 0) {
          hours += 24;
          d2--; // This might make d2 negative, but will be corrected in day calculation
        }

        // 2. Calculate Days
        // If d2 < d1, borrow days from m2
        if (d2 < d1) {
          m2--; // Go to previous month
          if (m2 < 1) { // If month becomes 0, go to Dec of previous year
            m2 = 12;
            y2--;
          }
          days = d2 + daysInMonth(m2, y2) - d1;
        } else {
          days = d2 - d1;
        }

        // 3. Calculate Months
        // If m2 < m1, borrow months from y2
        if (m2 < m1) {
          m2 += 12;
          y2--;
        }
        months = m2 - m1;
        // 4. Calculate Years
        years = y2 - y1;

        Serial.println("--- Time Difference Calculation ---");
        Serial.print("End Date:   ");
        Serial.println(endDate.timestamp(DateTime::TIMESTAMP_FULL));
        Serial.print("Start Date: ");
        Serial.println(startDate.timestamp(DateTime::TIMESTAMP_FULL));

        Serial.print("Duration: ");
        Serial.print(years);
        Serial.print(" years, ");
        Serial.print(months);
        Serial.print(" months, ");
        Serial.print(days);
        Serial.print(" days, ");
        Serial.print(hours);
        Serial.print(" hours, ");
        Serial.print(minutes);
        Serial.print(" minutes, ");
        Serial.print(seconds);
        Serial.println(" seconds.");

        Serial.println();

        TimeSpan toNextBday = nextBday-now;
        showTimeSpan("Next Bday in:", toNextBday);

      String strYear=" years, ";
      if (years==1 || years==0) strYear=" year, ";
      String strMonth=" months and ";
      if (months==1 || months==0) strMonth=" month and ";
      String strDay=" days old.";
      if(days==1 || days==0) strDay=" day old.";
      String strNextDay= " days           ";
      if (toNextBday.days()==1 || toNextBday.days()==0) strNextDay=" day         ";

      String message=preferences.getString("babyName_1")+" is "+ String(years) +strYear+ String(months) + strMonth+ String(days)+strDay+"       The next annual milestone is in "+String(toNextBday.days()+1)+strNextDay; 
      
      if (preferences.getInt("birthYear_2") != 1970){
        Serial.print("2nd birthyear");
        Serial.println(preferences.getInt("birthYear_2"));
        
        // Define a past or future date for comparison
        DateTime startDate(preferences.getInt("birthYear_2"), preferences.getInt("birthMonth_2"), preferences.getInt("birthDate_2"), 0, 0, 0); // January 15, 2023, 10:30:00

        bool bdayPassed=true;
        if (preferences.getInt("birthMonth_2")>now.month()){
          bdayPassed=false;
        }else if (preferences.getInt("birthMonth_2")==now.month()){
          if (preferences.getInt("birthDate_2")>now.day()){
            bdayPassed=false;
          }
        }
        int offset=1;
        if (bdayPassed){
          offset=1;
        } else{
          offset=0;
        }

        DateTime nextBday (now.year()+offset, preferences.getInt("birthMonth_2"), preferences.getInt("birthDate_2"), 0, 0, 0);

        //showDate("dt2", dt2);
        // --- Calculate Year, Month, Day, Hour, Minute, Second difference ---
        // We'll use the more accurate calendar-aware method.
        // Make sure 'endDate' is later than 'startDate' for the calculation to make sense.
        DateTime endDate = now; // Use 'today' for the end date
        //DateTime endDate(2025, 9, 18, 9, 0, 0);

        // Temporarily swap if start date is actually after end date
        if (startDate.unixtime() > endDate.unixtime()) {
            DateTime temp = startDate;
            startDate = endDate;
            endDate = temp;
            Serial.println("Note: Start and End dates swapped for calculation.");
        }

        int years = 0;
        int months = 0;
        int days = 0;
        int hours = 0;
        int minutes = 0;
        int seconds = 0;

        // Initial values
        int d1 = startDate.day();
        int m1 = startDate.month();
        int y1 = startDate.year();
        int h1 = startDate.hour();
        int min1 = startDate.minute();
        int s1 = startDate.second();

        int d2 = endDate.day();
        int m2 = endDate.month();
        int y2 = endDate.year();
        int h2 = endDate.hour();
        int min2 = endDate.minute();
        int s2 = endDate.second();

        // 1. Calculate Seconds, Minutes, Hours
        seconds = s2 - s1;
        minutes = min2 - min1;
        hours = h2 - h1;

        if (seconds < 0) {
          seconds += 60;
          minutes--;
        }
        if (minutes < 0) {
          minutes += 60;
          hours--;
        }
        if (hours < 0) {
          hours += 24;
          d2--; // This might make d2 negative, but will be corrected in day calculation
        }

        // 2. Calculate Days
        // If d2 < d1, borrow days from m2
        if (d2 < d1) {
          m2--; // Go to previous month
          if (m2 < 1) { // If month becomes 0, go to Dec of previous year
            m2 = 12;
            y2--;
          }
          days = d2 + daysInMonth(m2, y2) - d1;
        } else {
          days = d2 - d1;
        }

        // 3. Calculate Months
        // If m2 < m1, borrow months from y2
        if (m2 < m1) {
          m2 += 12;
          y2--;
        }
        months = m2 - m1;
        // 4. Calculate Years
        years = y2 - y1;

        Serial.println("--- Time Difference Calculation ---");
        Serial.print("End Date:   ");
        Serial.println(endDate.timestamp(DateTime::TIMESTAMP_FULL));
        Serial.print("Start Date: ");
        Serial.println(startDate.timestamp(DateTime::TIMESTAMP_FULL));

        Serial.print("Duration: ");
        Serial.print(years);
        Serial.print(" years, ");
        Serial.print(months);
        Serial.print(" months, ");
        Serial.print(days);
        Serial.print(" days, ");
        Serial.print(hours);
        Serial.print(" hours, ");
        Serial.print(minutes);
        Serial.print(" minutes, ");
        Serial.print(seconds);
        Serial.println(" seconds.");

        Serial.println();

        TimeSpan toNextBday = nextBday-now;
        showTimeSpan("Next Bday in:", toNextBday);

      String strYear=" years, ";
      if (years==1 || years==0) strYear=" year, ";
      String strMonth=" months and ";
      if (months==1 || months==0) strMonth=" month and ";
      String strDay=" days old.";
      if(days==1 || days==0) strDay=" day old.";
      String strNextDay= " days           ";
      if (toNextBday.days()==1 || toNextBday.days()==0) strNextDay=" day         ";

      message+="         "+preferences.getString("babyName_2")+" is "+ String(years) +strYear+ String(months) + strMonth+ String(days)+strDay+"           My next birthday is in "+String(toNextBday.days()+1)+strNextDay;

      }

      if (preferences.getInt("birthYear_3") != 1970){
        // Define a past or future date for comparison
        DateTime startDate(preferences.getInt("birthYear_3"), preferences.getInt("birthMonth_3"), preferences.getInt("birthDate_3"), 0, 0, 0); // January 15, 2023, 10:30:00

        bool bdayPassed=true;
        if (preferences.getInt("birthMonth_3")>now.month()){
          bdayPassed=false;
        }else if (preferences.getInt("birthMonth_3")==now.month()){
          if (preferences.getInt("birthDate_3")>now.day()){
            bdayPassed=false;
          }
        }
        int offset=1;
        if (bdayPassed){
          offset=1;
        } else{
          offset=0;
        }

        DateTime nextBday (now.year()+offset, preferences.getInt("birthMonth_3"), preferences.getInt("birthDate_3"), 0, 0, 0);

        //showDate("dt2", dt2);
        // --- Calculate Year, Month, Day, Hour, Minute, Second difference ---
        // We'll use the more accurate calendar-aware method.
        // Make sure 'endDate' is later than 'startDate' for the calculation to make sense.
        DateTime endDate = now; // Use 'today' for the end date
        //DateTime endDate(2025, 9, 18, 9, 0, 0);

        // Temporarily swap if start date is actually after end date
        if (startDate.unixtime() > endDate.unixtime()) {
            DateTime temp = startDate;
            startDate = endDate;
            endDate = temp;
            Serial.println("Note: Start and End dates swapped for calculation.");
        }

        int years = 0;
        int months = 0;
        int days = 0;
        int hours = 0;
        int minutes = 0;
        int seconds = 0;

        // Initial values
        int d1 = startDate.day();
        int m1 = startDate.month();
        int y1 = startDate.year();
        int h1 = startDate.hour();
        int min1 = startDate.minute();
        int s1 = startDate.second();

        int d2 = endDate.day();
        int m2 = endDate.month();
        int y2 = endDate.year();
        int h2 = endDate.hour();
        int min2 = endDate.minute();
        int s2 = endDate.second();

        // 1. Calculate Seconds, Minutes, Hours
        seconds = s2 - s1;
        minutes = min2 - min1;
        hours = h2 - h1;

        if (seconds < 0) {
          seconds += 60;
          minutes--;
        }
        if (minutes < 0) {
          minutes += 60;
          hours--;
        }
        if (hours < 0) {
          hours += 24;
          d2--; // This might make d2 negative, but will be corrected in day calculation
        }

        // 2. Calculate Days
        // If d2 < d1, borrow days from m2
        if (d2 < d1) {
          m2--; // Go to previous month
          if (m2 < 1) { // If month becomes 0, go to Dec of previous year
            m2 = 12;
            y2--;
          }
          days = d2 + daysInMonth(m2, y2) - d1;
        } else {
          days = d2 - d1;
        }

        // 3. Calculate Months
        // If m2 < m1, borrow months from y2
        if (m2 < m1) {
          m2 += 12;
          y2--;
        }
        months = m2 - m1;
        // 4. Calculate Years
        years = y2 - y1;

        Serial.println("--- Time Difference Calculation ---");
        Serial.print("End Date:   ");
        Serial.println(endDate.timestamp(DateTime::TIMESTAMP_FULL));
        Serial.print("Start Date: ");
        Serial.println(startDate.timestamp(DateTime::TIMESTAMP_FULL));

        Serial.print("Duration: ");
        Serial.print(years);
        Serial.print(" years, ");
        Serial.print(months);
        Serial.print(" months, ");
        Serial.print(days);
        Serial.print(" days, ");
        Serial.print(hours);
        Serial.print(" hours, ");
        Serial.print(minutes);
        Serial.print(" minutes, ");
        Serial.print(seconds);
        Serial.println(" seconds.");

        Serial.println();

        TimeSpan toNextBday = nextBday-now;
        showTimeSpan("Next Bday in:", toNextBday);

      String strYear=" years, ";
      if (years==1 || years==0) strYear=" year, ";
      String strMonth=" months and ";
      if (months==1 || months==0) strMonth=" month and ";
      String strDay=" days old.";
      if(days==1 || days==0) strDay=" day old.";
      String strNextDay= " days           ";
      if (toNextBday.days()==1 || toNextBday.days()==0) strNextDay=" day         ";

      message+="         "+preferences.getString("babyName_3")+" is "+ String(years) +strYear+ String(months) + strMonth+ String(days)+strDay+"           My next birthday is in "+String(toNextBday.days()+1)+strNextDay;

      }

      message.toCharArray(newMessage, message.length() + 1);
      strcpy(curMessage, newMessage);

      displayMessageFlag=true;
    }

    Serial.println(millis());
    P.displayReset();
  }

  //readSerial();
  
}