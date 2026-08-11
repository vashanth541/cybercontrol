// ============================================================
// CYBERSHIELD COMMUNITY
// ESP8266 EDGE SECURITY SYSTEM
//
// Detect -> Analyze -> Block -> Protect -> Alert
//
// Hardware:
//   ESP8266 NodeMCU
//   HC-SR04 Ultrasonic Sensor
//   SSD1306 OLED 128x64 I2C
//   Green LED
//   Red LED
//   Buzzer
//   Relay
//
// Pin configuration:
//   D1 = OLED SCL
//   D2 = OLED SDA
//   D5 = HC-SR04 TRIG
//   D6 = HC-SR04 ECHO
//   D7 = GREEN LED
//   D8 = RED LED
//   D0 = BUZZER
//   D4 = RELAY
// ============================================================


// ============================================================
// D-PIN DEFINITIONS
// ============================================================

#define D0 16
#define D1 5
#define D2 4
#define D3 0
#define D4 2
#define D5 14
#define D6 12
#define D7 13
#define D8 15


// ============================================================
// LIBRARIES
// ============================================================

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>


// ============================================================
// WIFI SETTINGS
// ============================================================

const char* WIFI_SSID = "...";
const char* WIFI_PASSWORD = "12345677";


// ============================================================
// WEB AUTHENTICATION
// ============================================================

const char* WEB_USER = "admin";
const char* WEB_PASSWORD = "cybershield123";


// ============================================================
// HARDWARE
// ============================================================

#define OLED_SDA D2
#define OLED_SCL D1

#define TRIG_PIN D5
#define ECHO_PIN D6

#define GREEN_LED D7
#define RED_LED D8

#define BUZZER_PIN D0

#define RELAY_PIN D4


// ============================================================
// OLED
// ============================================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);


// ============================================================
// WEB SERVER
// ============================================================

ESP8266WebServer server(80);


// ============================================================
// THREAT LEVEL
// ============================================================

enum ThreatLevel {

  THREAT_LOW,

  THREAT_MEDIUM,

  THREAT_HIGH
};

ThreatLevel threatLevel =
  THREAT_LOW;


// ============================================================
// SENSOR VARIABLES
// ============================================================

float distanceCM = 0.0;

float previousDistance = 0.0;

bool sensorValid = false;

unsigned long lastSensorRead = 0;

const unsigned long SENSOR_INTERVAL = 300;


// ============================================================
// ACTUATOR STATES
// ============================================================

bool relayState = false;

bool buzzerState = false;


// ============================================================
// SECURITY VARIABLES
// ============================================================

bool securityEnabled = true;

bool attackDetected = false;

unsigned long lastThreatTime = 0;

unsigned long blockedCommands = 0;

unsigned long totalCommands = 0;
// THREAT SCORING
int threatScore = 0;

const int MAX_THREAT_SCORE = 100;

// ============================================================
// COMMAND RATE LIMITING
// ============================================================

unsigned long commandTimes[10];

int commandIndex = 0;

const int MAX_COMMANDS = 10;

const unsigned long COMMAND_WINDOW = 5000;


// ============================================================
// SECURITY EVENT LOG
// ============================================================

#define MAX_EVENTS 10

String eventLog[MAX_EVENTS];

int eventCount = 0;


// ============================================================
// LAST CLIENT
// ============================================================

String lastClientIP = "None";


// ============================================================
// ADD SECURITY EVENT
// ============================================================

void addSecurityEvent(String eventText) {

  String timeText =
    String(millis() / 1000);

  String finalEvent =
    "[" +
    timeText +
    "s] " +
    eventText;


  if (eventCount < MAX_EVENTS) {

    eventLog[eventCount] =
      finalEvent;

    eventCount++;

  }

  else {

    for (
      int i = 0;
      i < MAX_EVENTS - 1;
      i++
    ) {

      eventLog[i] =
        eventLog[i + 1];
    }

    eventLog[MAX_EVENTS - 1] =
      finalEvent;
  }


  Serial.println(
    "SECURITY EVENT: " +
    finalEvent
  );
}


// ============================================================
// THREAT TEXT
// ============================================================

String getThreatText() {

  if (
    threatLevel ==
    THREAT_HIGH
  ) {

    return "HIGH";
  }


  if (
    threatLevel ==
    THREAT_MEDIUM
  ) {

    return "MEDIUM";
  }


  return "LOW";
}


// ============================================================
// SET THREAT
// ============================================================

void setThreat(
  ThreatLevel level,
  String reason
) {

  if (
    level >
    threatLevel
  ) {

    threatLevel =
      level;

    attackDetected =
      true;

    lastThreatTime =
      millis();

    addSecurityEvent(
      reason
    );
  }

  else if (
    level ==
    threatLevel
  ) {

    attackDetected =
      true;

    lastThreatTime =
      millis();

    addSecurityEvent(
      reason
    );
  }
}


// ============================================================
// SAFE STATE
// ============================================================

void enterSafeState() {

  // Relay OFF

  relayState =
    false;

  digitalWrite(
    RELAY_PIN,
    LOW
  );


  // Green LED OFF

  digitalWrite(
    GREEN_LED,
    LOW
  );


  // Red LED ON

  digitalWrite(
    RED_LED,
    HIGH
  );


  // Security buzzer ON

  buzzerState =
    true;

  digitalWrite(
    BUZZER_PIN,
    HIGH
  );
}


// ============================================================
// NORMAL STATE
// ============================================================

void enterNormalState() {

  digitalWrite(
    GREEN_LED,
    HIGH
  );

  digitalWrite(
    RED_LED,
    LOW
  );

  // Don't automatically modify
  // buzzer here.
}


// ============================================================
// ULTRASONIC SENSOR
// ============================================================

void readDistance() {

  digitalWrite(
    TRIG_PIN,
    LOW
  );

  delayMicroseconds(2);


  digitalWrite(
    TRIG_PIN,
    HIGH
  );

  delayMicroseconds(10);


  digitalWrite(
    TRIG_PIN,
    LOW
  );


  long duration =
    pulseIn(
      ECHO_PIN,
      HIGH,
      30000
    );


  if (
    duration == 0
  ) {

    sensorValid =
      false;

    return;
  }


  float newDistance =
    duration *
    0.0343 /
    2.0;


  if (
    newDistance < 2 ||
    newDistance > 400
  ) {

    sensorValid =
      false;

    return;
  }


  sensorValid =
    true;


  distanceCM =
    newDistance;


  // ==========================================================
  // PHYSICAL ANOMALY DETECTION
  // ==========================================================

  if (
    previousDistance > 0
  ) {

    float difference =
      abs(
        distanceCM -
        previousDistance
      );


    if (
      difference > 100
    ) {

      setThreat(
        THREAT_MEDIUM,
        "Physical sensor anomaly detected"
      );
    }
  }


  previousDistance =
    distanceCM;
}


// ============================================================
// COMMAND RATE CHECK
// ============================================================

bool commandRateAllowed() {

  unsigned long now =
    millis();


  int recentCommands =
    0;


  for (
    int i = 0;
    i < MAX_COMMANDS;
    i++
  ) {

    if (
      now -
      commandTimes[i]
      <
      COMMAND_WINDOW
    ) {

      recentCommands++;
    }
  }


  if (
    recentCommands >=
    MAX_COMMANDS
  ) {

    return false;
  }


  commandTimes[
    commandIndex
  ] =
    now;


  commandIndex++;


  if (
    commandIndex >=
    MAX_COMMANDS
  ) {

    commandIndex =
      0;
  }


  return true;
}


// ============================================================
// AUTHENTICATION
// ============================================================

bool authenticateUser() {

  if (
    !server.authenticate(
      WEB_USER,
      WEB_PASSWORD
    )
  ) {

    lastClientIP =
      server.client()
        .remoteIP()
        .toString();


    blockedCommands++;


    setThreat(
      THREAT_HIGH,
      "Unauthorized command attempt from " +
      lastClientIP
    );


    enterSafeState();


    server.requestAuthentication();


    return false;
  }


  return true;
}


// ============================================================
// DASHBOARD LOGIN SECURITY
// ============================================================
//
// IMPORTANT:
// Authentication failure on the main dashboard is now
// considered a security event.
//
// ============================================================

bool authenticateDashboard() {

  if (
    !server.authenticate(
      WEB_USER,
      WEB_PASSWORD
    )
  ) {

    lastClientIP =
      server.client()
        .remoteIP()
        .toString();


    blockedCommands++;


    setThreat(
      THREAT_HIGH,
      "Unauthorized dashboard login attempt from " +
      lastClientIP
    );


    enterSafeState();


    server.requestAuthentication();


    return false;
  }


  return true;
}


// ============================================================
// COMMAND VALIDATION
// ============================================================

bool validCommand(
  String command
) {

  if (
    command ==
    "RELAY_ON"
  ) {

    return true;
  }


  if (
    command ==
    "RELAY_OFF"
  ) {

    return true;
  }


  if (
    command ==
    "BUZZER_ON"
  ) {

    return true;
  }


  if (
    command ==
    "BUZZER_OFF"
  ) {

    return true;
  }


  if (
    command ==
    "SAFE"
  ) {

    return true;
  }


  if (
    command ==
    "RESET_SECURITY"
  ) {

    return true;
  }


  return false;
}


// ============================================================
// PHYSICAL CONSISTENCY CHECK
// ============================================================

bool physicalStateAllows(
  String command
) {

  // If an object is extremely close,
  // prevent actuator activation.

  if (
    command ==
    "RELAY_ON"
  ) {

    if (
      sensorValid &&
      distanceCM < 10
    ) {

      return false;
    }
  }


  return true;
}


// ============================================================
// COMMAND HANDLER
// ============================================================

void handleCommand() {

  totalCommands++;


  lastClientIP =
    server.client()
      .remoteIP()
      .toString();


  // ==========================================================
  // AUTHENTICATION
  // ==========================================================

  if (
    !authenticateUser()
  ) {

    return;
  }


  // ==========================================================
  // RATE LIMIT
  // ==========================================================

  if (
    !commandRateAllowed()
  ) {

    blockedCommands++;


    setThreat(
      THREAT_HIGH,
      "Command flooding detected"
    );


    enterSafeState();


    server.send(
      429,
      "application/json",
      "{\"status\":\"BLOCKED\",\"reason\":\"Rate limit exceeded\"}"
    );


    return;
  }


  // ==========================================================
  // COMMAND ARGUMENT
  // ==========================================================

  if (
    !server.hasArg(
      "cmd"
    )
  ) {

    server.send(
      400,
      "application/json",
      "{\"status\":\"BLOCKED\",\"reason\":\"Missing command\"}"
    );


    return;
  }


  String command =
    server.arg(
      "cmd"
    );


  command.toUpperCase();


  // ==========================================================
  // COMMAND VALIDATION
  // ==========================================================

  if (
    !validCommand(
      command
    )
  ) {

    blockedCommands++;


    setThreat(
      THREAT_HIGH,
      "Invalid command blocked"
    );


    enterSafeState();


    server.send(
      403,
      "application/json",
      "{\"status\":\"BLOCKED\",\"reason\":\"Invalid command\"}"
    );


    return;
  }


  // ==========================================================
  // PHYSICAL SAFETY
  // ==========================================================

  if (
    !physicalStateAllows(
      command
    )
  ) {

    blockedCommands++;


    setThreat(
      THREAT_HIGH,
      "Command inconsistent with physical state"
    );


    enterSafeState();


    server.send(
      403,
      "application/json",
      "{\"status\":\"BLOCKED\",\"reason\":\"Physical safety rule\"}"
    );


    return;
  }


  // ==========================================================
  // RELAY ON
  // ==========================================================

  if (
    command ==
    "RELAY_ON"
  ) {

    relayState =
      true;


    digitalWrite(
      RELAY_PIN,
      HIGH
    );


    addSecurityEvent(
      "Authorized RELAY_ON command"
    );
  }


  // ==========================================================
  // RELAY OFF
  // ==========================================================

  else if (
    command ==
    "RELAY_OFF"
  ) {

    relayState =
      false;


    digitalWrite(
      RELAY_PIN,
      LOW
    );


    addSecurityEvent(
      "Authorized RELAY_OFF command"
    );
  }


  // ==========================================================
  // BUZZER ON
  // ==========================================================

  else if (
    command ==
    "BUZZER_ON"
  ) {

    buzzerState =
      true;


    digitalWrite(
      BUZZER_PIN,
      HIGH
    );


    addSecurityEvent(
      "Authorized BUZZER_ON command"
    );
  }


  // ==========================================================
  // BUZZER OFF
  // ==========================================================

  else if (
    command ==
    "BUZZER_OFF"
  ) {

    buzzerState =
      false;


    digitalWrite(
      BUZZER_PIN,
      LOW
    );


    addSecurityEvent(
      "Authorized BUZZER_OFF command"
    );
  }


  // ==========================================================
  // SAFE
  // ==========================================================

  else if (
    command ==
    "SAFE"
  ) {

    relayState =
      false;


    digitalWrite(
      RELAY_PIN,
      LOW
    );


    buzzerState =
      true;


    digitalWrite(
      BUZZER_PIN,
      HIGH
    );


    addSecurityEvent(
      "SAFE command executed"
    );
  }


  // ==========================================================
  // RESET SECURITY
  // ==========================================================

  else if (
    command ==
    "RESET_SECURITY"
  ) {

    threatLevel =
      THREAT_LOW;


    attackDetected =
      false;


    buzzerState =
      false;


    digitalWrite(
      BUZZER_PIN,
      LOW
    );


    enterNormalState();


    addSecurityEvent(
      "Security state reset"
    );
  }


  // ==========================================================
  // RESPONSE
  // ==========================================================

  server.send(
    200,
    "application/json",
    "{\"status\":\"ALLOWED\",\"command\":\"" +
    command +
    "\"}"
  );
}


// ============================================================
// STATUS API
// ============================================================

void handleStatus() {

  // Protect status information

  if (
    !authenticateUser()
  ) {

    return;
  }


  String json =
    "{";


  json +=
    "\"distance\":";


  json +=
    String(
      distanceCM,
      1
    );


  json +=
    ",\"sensorValid\":";


  json +=
    sensorValid
      ? "true"
      : "false";


  json +=
    ",\"threat\":\"";


  json +=
    getThreatText();


  json +=
    "\"";


  json +=
    ",\"relay\":";


  json +=
    relayState
      ? "true"
      : "false";


  json +=
    ",\"buzzer\":";


  json +=
    buzzerState
      ? "true"
      : "false";


  json +=
    ",\"attack\":";


  json +=
    attackDetected
      ? "true"
      : "false";


  json +=
    ",\"blocked\":";


  json +=
    String(
      blockedCommands
    );


  json +=
    ",\"commands\":";


  json +=
    String(
      totalCommands
    );


  json +=
    ",\"lastClient\":\"";


  json +=
    lastClientIP;


  json +=
    "\"";


  json +=
    ",\"uptime\":";


  json +=
    String(
      millis() / 1000
    );


  json +=
    "}";


  server.send(
    200,
    "application/json",
    json
  );
}


// ============================================================
// SECURITY EVENTS API
// ============================================================

void handleEvents() {

  // Protect security logs

  if (
    !authenticateUser()
  ) {

    return;
  }


  String json =
    "[";


  for (
    int i = 0;
    i < eventCount;
    i++
  ) {

    json +=
      "\"";


    String safeEvent =
      eventLog[i];


    safeEvent.replace(
      "\"",
      "'"
    );


    json +=
      safeEvent;


    json +=
      "\"";


    if (
      i <
      eventCount - 1
    ) {

      json +=
        ",";
    }
  }


  json +=
    "]";


  server.send(
    200,
    "application/json",
    json
  );
}


// ============================================================
// DASHBOARD
// ============================================================

void handleRoot() {

  // ==========================================================
  // AUTHENTICATION
  // ==========================================================

  if (
    !authenticateDashboard()
  ) {

    return;
  }


  String html = R"rawliteral(

<!DOCTYPE html>

<html>

<head>

<meta name="viewport"
content="width=device-width,initial-scale=1">

<title>CyberShield Community</title>


<style>

body {
  background:#07111f;
  color:#e8f1ff;
  font-family:Arial;
  margin:0;
  padding:20px;
}

h1 {
  color:#00e5ff;
}

.container {
  max-width:900px;
  margin:auto;
}

.grid {
  display:grid;
  grid-template-columns:
  repeat(auto-fit,minmax(220px,1fr));
  gap:15px;
}

.card {
  background:#101d30;
  padding:20px;
  border-radius:15px;
  box-shadow:0 0 10px #000;
}

.value {
  font-size:30px;
  font-weight:bold;
  margin-top:10px;
}

.low {
  color:#00ff88;
}

.medium {
  color:#ffd000;
}

.high {
  color:#ff4040;
}

button {
  padding:12px 18px;
  margin:5px;
  border:none;
  border-radius:8px;
  cursor:pointer;
  font-weight:bold;
}

.green {
  background:#00c878;
}

.red {
  background:#ff4040;
  color:white;
}

.blue {
  background:#00aaff;
  color:white;
}

.yellow {
  background:#e5ad00;
  color:white;
}

#events {
  background:#050b14;
  padding:10px;
  height:200px;
  overflow:auto;
  font-family:monospace;
}

</style>

</head>


<body>

<div class="container">


<h1>
🛡 CyberShield Community
</h1>


<p>
Edge Security & Cyber-Physical Monitoring
</p>


<!-- ======================================================
     STATUS
====================================================== -->

<div class="grid">


<div class="card">

<h3>
System Status
</h3>

<div
id="system"
class="value low">

PROTECTED

</div>

</div>


<div class="card">

<h3>
Threat Level
</h3>

<div
id="threat"
class="value low">

LOW

</div>

</div>


<div class="card">

<h3>
Distance
</h3>

<div
id="distance"
class="value">

-- cm

</div>

</div>


<div class="card">

<h3>
Actuator
</h3>

<div
id="relay"
class="value">

OFF

</div>

</div>


<div class="card">

<h3>
Buzzer
</h3>

<div
id="buzzer"
class="value">

OFF

</div>

</div>


<div class="card">

<h3>
Blocked Commands
</h3>

<div
id="blocked"
class="value">

0

</div>

</div>


<div class="card">

<h3>
Last Client
</h3>

<div
id="client"
class="value"
style="font-size:18px">

None

</div>

</div>


</div>


<br>


<!-- ======================================================
     SECURITY CONTROLS
====================================================== -->

<div class="card">

<h3>
Security Controls
</h3>


<button
class="green"
onclick="sendCommand('RELAY_ON')">

ACTUATOR ON

</button>


<button
class="red"
onclick="sendCommand('RELAY_OFF')">

ACTUATOR OFF

</button>


<br>


<button
class="yellow"
onclick="sendCommand('BUZZER_ON')">

🔊 BUZZER ON

</button>


<button
class="red"
onclick="sendCommand('BUZZER_OFF')">

🔇 BUZZER OFF

</button>


<br>


<button
class="blue"
onclick="sendCommand('SAFE')">

SAFE STATE

</button>


<button
onclick="sendCommand('RESET_SECURITY')">

RESET SECURITY

</button>


</div>


<br>


<!-- ======================================================
     SECURITY EVENTS
====================================================== -->

<div class="card">

<h3>
Security Events
</h3>


<div id="events">

Loading...

</div>


</div>


</div>


<script>


// ==========================================================
// STATUS
// ==========================================================

async function updateStatus() {

  try {

    const response =
      await fetch(
        '/api/status'
      );


    if (
      response.status === 401
    ) {

      return;
    }


    const data =
      await response.json();


    document.getElementById(
      'distance'
    ).innerText =
      data.distance +
      ' cm';


    document.getElementById(
      'relay'
    ).innerText =
      data.relay
        ? 'ON'
        : 'OFF';


    document.getElementById(
      'buzzer'
    ).innerText =
      data.buzzer
        ? 'ON'
        : 'OFF';


    document.getElementById(
      'blocked'
    ).innerText =
      data.blocked;


    document.getElementById(
      'client'
    ).innerText =
      data.lastClient;


    let threat =
      document.getElementById(
        'threat'
      );


    threat.innerText =
      data.threat;


    threat.className =
      'value ' +
      data.threat.toLowerCase();


    let system =
      document.getElementById(
        'system'
      );


    if (
      data.attack
    ) {

      system.innerText =
        'THREAT DETECTED';


      system.className =
        'value high';

    }

    else {

      system.innerText =
        'PROTECTED';


      system.className =
        'value low';
    }

  }

  catch(error) {

    console.log(
      'Status error:',
      error
    );
  }
}


// ==========================================================
// EVENTS
// ==========================================================

async function updateEvents() {

  try {

    const response =
      await fetch(
        '/api/events'
      );


    if (
      response.status === 401
    ) {

      return;
    }


    const events =
      await response.json();


    let box =
      document.getElementById(
        'events'
      );


    box.innerHTML =
      events
        .slice()
        .reverse()
        .join('<br>');

  }

  catch(error) {

    console.log(
      'Events error:',
      error
    );
  }
}


// ==========================================================
// SEND COMMAND
// ==========================================================

async function sendCommand(
  cmd
) {

  try {

    const response =
      await fetch(
        '/api/command?cmd=' +
        encodeURIComponent(
          cmd
        )
      );


    const result =
      await response.json();


    alert(
      result.status +
      ': ' +
      (
        result.reason ||
        result.command ||
        ''
      )
    );


    updateStatus();

    updateEvents();

  }

  catch(error) {

    console.log(
      'Command error:',
      error
    );


    alert(
      'Command failed'
    );
  }
}


// ==========================================================
// AUTO UPDATE
// ==========================================================

setInterval(
  updateStatus,
  1000
);


setInterval(
  updateEvents,
  2000
);


updateStatus();

updateEvents();

</script>

</body>

</html>

)rawliteral";


  server.send(
    200,
    "text/html",
    html
  );
}


// ============================================================
// OLED
// ============================================================

void updateOLED() {

  display.clearDisplay();


  display.setTextColor(
    SSD1306_WHITE
  );


  display.setTextSize(1);


  display.setCursor(
    0,
    0
  );


  display.println(
    "CYBERSHIELD COMMUNITY"
  );


  display.setCursor(
    0,
    14
  );


  display.print(
    "DIST: "
  );


  if (
    sensorValid
  ) {

    display.print(
      distanceCM,
      1
    );


    display.println(
      " cm"
    );

  }

  else {

    display.println(
      "ERROR"
    );
  }


  display.setCursor(
    0,
    27
  );


  display.print(
    "THREAT: "
  );


  display.println(
    getThreatText()
  );


  display.setCursor(
    0,
    40
  );


  if (
    attackDetected
  ) {

    display.println(
      "!! THREAT DETECTED !!"
    );

  }

  else {

    display.println(
      "SYSTEM: PROTECTED"
    );
  }


  display.setCursor(
    0,
    53
  );


  display.print(
    "ACTUATOR: "
  );


  display.println(
    relayState
      ? "ON"
      : "OFF"
  );


  display.display();
}


// ============================================================
// WIFI
// ============================================================

void connectWiFi() {

  Serial.println();


  Serial.print(
    "Connecting to WiFi: "
  );


  Serial.println(
    WIFI_SSID
  );


  WiFi.mode(
    WIFI_STA
  );


  WiFi.begin(
    WIFI_SSID,
    WIFI_PASSWORD
  );


  int attempts =
    0;


  while (
    WiFi.status() !=
    WL_CONNECTED &&
    attempts < 30
  ) {

    delay(500);

    Serial.print(".");

    attempts++;
  }


  Serial.println();


  if (
    WiFi.status() ==
    WL_CONNECTED
  ) {

    Serial.println(
      "WiFi connected!"
    );


    Serial.print(
      "IP Address: "
    );


    Serial.println(
      WiFi.localIP()
    );

  }

  else {

    Serial.println(
      "WiFi connection failed!"
    );


    Serial.println(
      "Restarting..."
    );


    delay(3000);


    ESP.restart();
  }
}


// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(
    115200
  );


  delay(500);


  Serial.println();

  Serial.println(
    "================================"
  );

  Serial.println(
    "   CYBERSHIELD COMMUNITY"
  );

  Serial.println(
    "   EDGE SECURITY SYSTEM"
  );

  Serial.println(
    "================================"
  );


  // ==========================================================
  // GPIO
  // ==========================================================

  pinMode(
    TRIG_PIN,
    OUTPUT
  );


  pinMode(
    ECHO_PIN,
    INPUT
  );


  pinMode(
    GREEN_LED,
    OUTPUT
  );


  pinMode(
    RED_LED,
    OUTPUT
  );


  pinMode(
    BUZZER_PIN,
    OUTPUT
  );


  pinMode(
    RELAY_PIN,
    OUTPUT
  );


  digitalWrite(
    TRIG_PIN,
    LOW
  );


  digitalWrite(
    GREEN_LED,
    LOW
  );


  digitalWrite(
    RED_LED,
    LOW
  );


  digitalWrite(
    BUZZER_PIN,
    LOW
  );


  digitalWrite(
    RELAY_PIN,
    LOW
  );


  // ==========================================================
  // OLED
  // ==========================================================

  Wire.begin(
    OLED_SDA,
    OLED_SCL
  );


  if (
    !display.begin(
      SSD1306_SWITCHCAPVCC,
      OLED_ADDRESS
    )
  ) {

    Serial.println(
      "OLED initialization failed!"
    );

  }

  else {

    display.clearDisplay();


    display.setTextColor(
      SSD1306_WHITE
    );


    display.setTextSize(2);


    display.setCursor(
      5,
      10
    );


    display.println(
      "CyberShield"
    );


    display.setTextSize(1);


    display.setCursor(
      25,
      40
    );


    display.println(
      "Starting..."
    );


    display.display();


    delay(1500);
  }


  // ==========================================================
  // WIFI
  // ==========================================================

  connectWiFi();


  // ==========================================================
  // SECURITY STARTUP EVENTS
  // ==========================================================

  addSecurityEvent(
    "CyberShield started"
  );


  addSecurityEvent(
    "Security engine active"
  );


  // ==========================================================
  // WEB ROUTES
  // ==========================================================

  server.on(
    "/",
    HTTP_GET,
    handleRoot
  );


  server.on(
    "/api/status",
    HTTP_GET,
    handleStatus
  );


  server.on(
    "/api/events",
    HTTP_GET,
    handleEvents
  );


  server.on(
    "/api/command",
    HTTP_GET,
    handleCommand
  );


  server.begin();


  Serial.println(
    "Web server started."
  );


  Serial.print(
    "Open dashboard: http://"
  );


  Serial.println(
    WiFi.localIP()
  );


  enterNormalState();
}


// ============================================================
// MAIN LOOP
// ============================================================

void loop() {

  // ==========================================================
  // WEB SERVER
  // ==========================================================

  server.handleClient();


  // ==========================================================
  // SENSOR
  // ==========================================================

  if (
    millis() -
    lastSensorRead >=
    SENSOR_INTERVAL
  ) {

    lastSensorRead =
      millis();


    readDistance();


    updateOLED();
  }


  // ==========================================================
  // AUTOMATIC THREAT PROTECTION
  // ==========================================================

  if (
    attackDetected
  ) {

    enterSafeState();


    // After 30 seconds without
    // another threat, HIGH becomes
    // MEDIUM. It remains detected
    // until RESET SECURITY.

    if (
      millis() -
      lastThreatTime >
      30000
    ) {

      if (
        threatLevel ==
        THREAT_HIGH
      ) {

        threatLevel =
          THREAT_MEDIUM;
      }
    }
  }


  delay(5);
}