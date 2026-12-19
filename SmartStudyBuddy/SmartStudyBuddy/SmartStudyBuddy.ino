
/**************************************************************************
  WEATHER-AWARE POMODORO STUDY BUDDY

  Hardware: LILYGO ESP32 T-Display + HC-SR04 + phone button

  DISPLAY: 240 x 135, landscape, retro color interface

  BUTTONS:
  GPIO 0  = Start / Pause
  GPIO 35 = Short press: another activity; hold: reset current timer

  SENSORS:
  GPIO 25 = TRIG, GPIO 26 = ECHO (voltage divider)
  GPIO 27 = Phone button

  TIMER:
  Study       = 25 minutes
  Short break = 5 minutes
  Long break  = 15 minutes after 4 study sessions

  APIS:
  Weather = Open-Meteo
  AI = Gemini through Cloudflare Worker
**************************************************************************/

#include "TFT_eSPI.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Arduino_JSON.h>
#include "assets.h"


// ==================================================
// 1. WIFI SETTINGS
// ==================================================

const char* ssid = "Baitjaber";
const char* password = "aarjaber";

// ==================================================
// 2. API URLS
// ==================================================
 
const char* weatherURL =
"https://api.open-meteo.com/v1/forecast?latitude=40.7128&longitude=-74.0060&current=temperature_2m,weather_code,wind_speed_10m&temperature_unit=celsius";

const char* workerURL =
"https://orange-pine-4418.mta2152.workers.dev/";

// ==================================================
// 3. BUTTONS
// ==================================================

#define BUTTON_LEFT 0
#define BUTTON_RIGHT 35

volatile bool leftButtonPressed = false;
bool rightRaw = HIGH;
bool rightStable = HIGH;
bool rightLongHandled = false;
unsigned long rightChangedAt = 0;
unsigned long rightDownAt = 0;
const unsigned long LONG_PRESS_TIME = 2000;

unsigned long lastLeftPress = 0;


const unsigned long DEBOUNCE_TIME = 250;

// ==================================================
// 4. DISPLAY
// ==================================================

TFT_eSPI tft = TFT_eSPI();

// ==================================================
// 5. SENSORS
// ==================================================

const int trigPin = 25;
const int echoPin = 26;
const int phonePin = 27;
const float PRESENCE_CM = 60.0;
const unsigned long ABSENCE_DELAY = 10000;
const unsigned long SENSOR_INTERVAL = 200;
bool studyRequested = false;
bool phonePresent = false;
bool personPresent = false;
bool seenPerson = false;
unsigned long lastSeen = 0;
unsigned long lastSensorRead = 0;
void checkStudySensors();

// ==================================================
// 6. TIMER SETTINGS
// ==================================================

const unsigned long STUDY_TIME =
  25UL * 60UL * 1000UL;

const unsigned long SHORT_BREAK =
  5UL * 60UL * 1000UL;

const unsigned long LONG_BREAK =
  15UL * 60UL * 1000UL;

enum TimerPhase {
  STUDY,
  SHORT_REST,
  LONG_REST
};

TimerPhase currentPhase = STUDY;

bool timerRunning = false;

unsigned long remainingTime = STUDY_TIME;

unsigned long lastTimerUpdate = 0;
unsigned long lastDisplayUpdate = 0;

int completedSessions = 0;
int phoneRemovals = 0, deskAbsences = 0;
unsigned long pausedMs = 0, pauseStarted = 0;
bool sessionStarted = false, pauseTracking = false;
bool logSaved = false;
const char* formURL = "https://docs.google.com/forms/d/e/1FAIpQLSeQyAi4vgm5iFjsyGeKa4GlItTzXGWem3Cz2LpvaN2AHvfh9g/formResponse";
void resetStats() {
  phoneRemovals = deskAbsences = 0;
  pausedMs = pauseStarted = 0;
  sessionStarted = pauseTracking = false;
}
void trackPause(bool running, unsigned long now) {
  if (running) {
    sessionStarted = true;
    if (pauseTracking) pausedMs += now - pauseStarted;
    pauseTracking = false;
  } else if (sessionStarted && !pauseTracking) {
    pauseStarted = now;
    pauseTracking = true;
  }
}
bool saveSession() {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClientSecure client;
  client.setInsecure(); // Prototype only: no certificate validation.
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(5000);
  if (!http.begin(client, formURL)) return false;
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  String data = "entry.611702897=" + String(completedSessions);
  data += "&entry.1541140204=" + String(STUDY_TIME / 60000UL);
  data += "&entry.272320694=" + String(phoneRemovals);
  data += "&entry.1073750681=" + String(deskAbsences);
  data += "&entry.1289785998=" + String(pausedMs / 1000UL);
  int code = http.POST(data);
  Serial.printf("Study log HTTP: %d\n", code);
  http.end();
  return code == 200;
}


// ==================================================
// 7. WEATHER VARIABLES
// ==================================================

double temperature = 0;
double windSpeed = 0;

int weatherCode = 0;

String weatherDescription = "Unknown";

bool weatherAvailable = false;

// ==================================================
// 8. AI VARIABLES
// ==================================================

String activity = "";




bool recommendationAvailable = false;

// Store previous suggestions during current break
String previousActivities[4];

int activityCount = 0;

// One automatic recommendation + three alternatives
int alternativeCount = 0;

const int MAX_ALTERNATIVES = 3;

int currentBreakDuration = 0;

// ==================================================
// 9. FUNCTION DECLARATIONS
// ==================================================

void fetchWeather();

bool getRecommendation(int breakDuration);

void getAnotherActivity();

String getWeatherDescription(int code);

void displayTimer();

void updateTimer();

void startPauseTimer();

void beginBreak();

void finishBreak();





void pressedLeftButton();

void handleRightButton();
void resetCurrentTimer();
void updateCountdown();

void drawWrappedText(String message, int x, int y,
                     int maxChars, int maxLines);

// ==================================================
// 10. SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  // Initialize display
  tft.init();
  tft.setRotation(1);
  tft.setSwapBytes(true);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextWrap(false);

  // Initialize buttons
  pinMode(BUTTON_LEFT, INPUT_PULLUP);
  pinMode(BUTTON_RIGHT, INPUT_PULLUP);

  attachInterrupt(
    digitalPinToInterrupt(BUTTON_LEFT),
    pressedLeftButton,
    FALLING
  );



  pinMode(trigPin, OUTPUT);
  digitalWrite(trigPin, LOW);
  pinMode(echoPin, INPUT);
  pinMode(phonePin, INPUT_PULLUP);

  // Connecting screen
  tft.setTextSize(2);
  tft.setCursor(10, 35);
  tft.println("STUDY BUDDY");

  tft.setTextSize(1);
  tft.setCursor(10, 65);
  tft.println("Connecting WiFi...");

  // Connect to WiFi
  WiFi.begin(ssid, password);

  unsigned long wifiStart = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - wifiStart < 20000
  ) {
    delay(500);
    Serial.println("Connecting to WiFi...");
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi connected!");

    Serial.println(WiFi.localIP());

    fetchWeather();

  } else {

    Serial.println("WiFi connection failed!");

  }

  displayTimer();
}

// ==================================================
// 11. SENSOR FUNCTIONS
// ==================================================

void checkStudySensors() {
  if (currentPhase != STUDY) return;
  unsigned long now = millis();
  bool oldPhone = phonePresent;
  bool oldPerson = personPresent;
  phonePresent = digitalRead(phonePin) == LOW;
  if (now - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = now;
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    unsigned long duration = pulseIn(echoPin, HIGH, 30000);
    float distance = duration * 0.0343 / 2;
    if (duration > 0 && distance >= 2 && distance <= PRESENCE_CM) {
      seenPerson = true;
      lastSeen = now;
    }
    personPresent = seenPerson && now - lastSeen < ABSENCE_DELAY;
  }
  bool shouldRun = studyRequested && phonePresent && personPresent;
  if (sessionStarted && studyRequested) {
    if (oldPhone && !phonePresent) phoneRemovals++;
    if (oldPerson && !personPresent) deskAbsences++;
  }
  trackPause(shouldRun, millis());
  bool changed = shouldRun != timerRunning;
  if (changed) {
    timerRunning = shouldRun;
    lastTimerUpdate = millis();
  }
  if (changed || oldPhone != phonePresent || oldPerson != personPresent) {
    displayTimer();
  }
}

// ==================================================
// 12. WEATHER CODE TRANSLATION
// ==================================================

String getWeatherDescription(int code) {

  if (code == 0) return "Clear";

  if (code == 1) return "Mainly clear";

  if (code == 2) return "Partly cloudy";

  if (code == 3) return "Overcast";

  if (code == 45 || code == 48)
    return "Foggy";

  if (code >= 51 && code <= 57)
    return "Drizzle";

  if (code >= 61 && code <= 67)
    return "Rainy";

  if (code >= 71 && code <= 77)
    return "Snowy";

  if (code >= 80 && code <= 82)
    return "Rain showers";

  if (code >= 85 && code <= 86)
    return "Snow showers";

  if (code >= 95 && code <= 99)
    return "Thunderstorms";

  return "Unknown";
}

// ==================================================
// 13. FETCH WEATHER
// ==================================================

void fetchWeather() {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("WiFi not connected");

    weatherAvailable = false;

    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;

  http.begin(client, weatherURL);

  int responseCode = http.GET();

  if (responseCode == 200) {

    String response = http.getString();

    Serial.println("Weather response:");
    Serial.println(response);

    JSONVar weatherData = JSON.parse(response);

    if (JSON.typeof(weatherData) == "undefined") {

      Serial.println("Weather parsing failed!");

      weatherAvailable = false;

      http.end();

      return;
    }

    JSONVar current = weatherData["current"];

    temperature =
      (double)current["temperature_2m"];

    weatherCode =
      (int)current["weather_code"];

    windSpeed =
      (double)current["wind_speed_10m"];

    weatherDescription =
      getWeatherDescription(weatherCode);

    weatherAvailable = true;

    Serial.println("Weather:");
    Serial.println(weatherDescription);
    Serial.println(temperature);

  } else {

    Serial.print("Weather HTTP error: ");
    Serial.println(responseCode);

    weatherAvailable = false;
  }

  http.end();
}

// ==================================================
// 14. GET AI RECOMMENDATION
// ==================================================

bool getRecommendation(int breakDuration) {

  if (
    WiFi.status() != WL_CONNECTED ||
    !weatherAvailable
  ) {

    Serial.println("Weather or WiFi unavailable");

    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;

  http.begin(client, workerURL);

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  // Create JSON request
  JSONVar requestData;

  requestData["weather"] = weatherDescription;

  requestData["temperature"] = temperature;

  requestData["break_duration"] = breakDuration;

  // Include previous recommendations
  JSONVar previousJSON = JSON.parse("[]");

  for (int i = 0; i < activityCount; i++) {

    previousJSON[i] = previousActivities[i];

  }

  requestData["previous_activities"] = previousJSON;

  String jsonData = JSON.stringify(requestData);

  Serial.println("Sending request to Gemini:");
  Serial.println(jsonData);

  // Send POST request
  int responseCode = http.POST(jsonData);

  if (responseCode == 200) {

    String response = http.getString();

    Serial.println("AI response:");
    Serial.println(response);

    JSONVar responseJSON = JSON.parse(response);

    if (JSON.typeof(responseJSON) == "undefined") {

      Serial.println("AI JSON parsing failed!");

      http.end();

      return false;
    }

        if (JSON.typeof(responseJSON["activity"]) != "string") {
       http.end();
       return false;
     }
     String newActivity = (const char*)responseJSON["activity"];
     newActivity.trim();
     if (newActivity.length() == 0 || newActivity.length() > 18 || activityCount >= 4) {
       http.end();
       return false;
     }

// Save recommendation history
    previousActivities[activityCount] = newActivity;

    activityCount++;

    // Update displayed recommendation
    activity = newActivity;

    recommendationAvailable = true;

    Serial.println("New activity:");
    Serial.println(activity);


    http.end();

    displayTimer();

    return true;

  } else {

    Serial.print("AI HTTP error: ");
    Serial.println(responseCode);

    String errorResponse = http.getString();

    Serial.println(errorResponse);

    http.end();

    return false;
  }
}

// ==================================================
// 15. REQUEST ANOTHER ACTIVITY
// ==================================================

void getAnotherActivity() {

  // Only available during breaks
  if (currentPhase == STUDY) {
    return;
  }

  if (remainingTime < 1000) {
    return;
  }

  // Check alternative limit
  if (alternativeCount >= MAX_ALTERNATIVES) {

    Serial.println("Maximum alternatives reached!");

    displayTimer();

    return;
  }

  Serial.println("Requesting another activity...");

  // Only count successful requests
  if (getRecommendation(currentBreakDuration)) {

    alternativeCount++;

    Serial.println("Alternatives used:");
    Serial.println(alternativeCount);

    displayTimer();

  } else {

    Serial.println("Could not get another activity.");

  }
}

// ==================================================
// 16. TEXT WRAPPING HELPER
// ==================================================

void drawWrappedText(
  String message,
  int x,
  int y,
  int maxChars,
  int maxLines
) {

  int position = 0;
  int lines = 0;

  while (
    position < message.length() &&
    lines < maxLines
  ) {

    int end = position + maxChars;

    if (end >= message.length()) {
      end = message.length();
    } else {

      int space = message.lastIndexOf(' ', end);

      if (space > position) {
        end = space;
      }
    }

    String line = message.substring(position, end);

    line.trim();

    tft.setCursor(x, y + lines * 10);

    tft.print(line);

    position = end;

    while (
      position < message.length() &&
      message.charAt(position) == ' '
    ) {
      position++;
    }

    lines++;
  }
}

// ==================================================
// 17. DISPLAY
// ==================================================

// Retro interface. All coordinates target 240 x 135 landscape.
const uint16_t BG = 0x1083, CREAM = 0xFF5B, LAV = 0xD51E;
const uint16_t PINK = 0xF4B4, GREEN = 0x7EAC, PANEL = 0x2927;
void centered(const String& msg, int x, int y, int size, uint16_t fg, uint16_t bg) {
  tft.setTextFont(1);
  tft.setTextSize(size);
  tft.setTextColor(fg, bg);
  tft.setCursor(x - tft.textWidth(msg)/2, y);
  tft.print(msg);
}
void drawWeather() {
  int x = 12, y = 12;
  if (!weatherAvailable) { centered("--F", 42, 8, 1, CREAM, BG); return; }
  uint16_t yellow = 0xFE8A;
  if (weatherCode <= 1) {
    tft.fillCircle(x,y,4,yellow);
    for (int i=0;i<8;i++) {
      float a=i*0.785398f;
      tft.drawLine(x+int(6*cos(a)),y+int(6*sin(a)),x+int(8*cos(a)),y+int(8*sin(a)),yellow);
    }
  } else {
    tft.fillCircle(x-3,y,4,LAV); tft.fillCircle(x+2,y-2,5,LAV);
    tft.fillRoundRect(x-8,y,17,5,2,LAV);
    if (weatherCode>=95) { tft.drawLine(x+2,y+4,x-2,y+8,yellow); tft.drawLine(x-2,y+8,x+2,y+8,yellow); }
    else if ((weatherCode>=71 && weatherCode<=77) || (weatherCode>=85 && weatherCode<=86)) {
      tft.drawPixel(x-4,y+7,CREAM); tft.drawPixel(x+3,y+8,CREAM);
    } else if (weatherCode>=51) {
      tft.drawLine(x-4,y+6,x-5,y+9,TFT_CYAN); tft.drawLine(x+4,y+6,x+3,y+9,TFT_CYAN);
    } else if (weatherCode==45 || weatherCode==48) tft.drawFastHLine(x-7,y+7,14,CREAM);
  }
  tft.setTextSize(1); tft.setTextColor(CREAM,BG); tft.setCursor(23,8);
  tft.print((int)round(temperature*1.8+32)); tft.print("F");
}
void updateCountdown() {
  unsigned long seconds = (remainingTime + 999) / 1000;
  char buf[16];
  snprintf(buf,sizeof(buf),"%02lu:%02lu",seconds/60,seconds%60);
  tft.fillRect(102,35,136,39,BG);
  centered(String(buf),170,40,4,CREAM,BG);
  if (currentPhase == STUDY) {
    int progress = (int)(228UL*(STUDY_TIME-remainingTime)/STUDY_TIME);
    tft.fillRoundRect(6,118,228,8,3,PANEL);
    if (progress>0) tft.fillRect(6,119,progress,6,GREEN);
  }
}
void displayTimer() {
  tft.fillScreen(BG);
  drawWeather();
  bool studying = currentPhase == STUDY;
  const uint16_t* mascot = study;
  String mode = "STUDY", status = "Stay focused!";
  uint16_t accent = GREEN;
  if (!studying) {
    mode = currentPhase == SHORT_REST ? "SHORT BREAK" : "LONG BREAK";
    mascot = currentPhase == SHORT_REST ? short_break : long_break;
    accent = LAV;
    if (!timerRunning) { mascot = paused; mode = "PAUSED"; }
  } else if (!studyRequested) { mascot = paused; mode = "PAUSED"; status = "Press start to focus"; accent = LAV; }
  else if (!phonePresent) { mascot = phone_removed; mode = "PHONE OUT"; status = "Return your phone"; accent = PINK; }
  else if (!personPresent) { mascot = stressed; mode = "AWAY"; status = "Return to your desk"; accent = PINK; }
  tft.fillRoundRect(72,3,110,17,5,accent);
  centered(mode,127,8,1,BG,accent);
  String index = studying ? String(completedSessions%4+1) : String(activityCount);
  centered(index+"/4",218,5,2,CREAM,BG);
  tft.pushImage(7,25,90,60,mascot,0x07E0);
  updateCountdown();
  if (studying) {
    centered(status,120,99,1,CREAM,BG);
  } else {
    tft.fillRoundRect(5,91,230,39,5,PANEL);
    tft.drawRoundRect(5,91,230,39,5,LAV);
    centered("SUGGESTED ACTIVITY",120,96,1,LAV,PANEL);
    String suggestion = recommendationAvailable ? activity : "Take a stretch";
    centered(suggestion,120,111,2,CREAM,PANEL);
  }
}
void showCompletion() {
  tft.fillScreen(BG);
  centered("SESSION COMPLETE!",120,8,2,GREEN,BG);
  tft.pushImage(75,30,90,60,completed,0x07E0);
  centered("Saving study log...",120,103,1,CREAM,BG);
  logSaved = saveSession();
  tft.fillRect(0,98,240,30,BG);
  centered(logSaved ? "Log submitted!" : "Log not confirmed",120,105,1,CREAM,BG);
  delay(2000);
}

// ==================================================
// 18. START / PAUSE TIMER
// ==================================================

void startPauseTimer() {

  if (currentPhase == STUDY) {
    studyRequested = !studyRequested;
    checkStudySensors();
  } else {
    timerRunning = !timerRunning;
  }

  lastTimerUpdate = millis();

  Serial.println(
    timerRunning ? "Timer started" : "Timer paused"
  );

  displayTimer();
}

// ==================================================
// 19. BEGIN BREAK
// ==================================================

void beginBreak() {

  timerRunning = false;

  studyRequested = false;

  // Reset recommendation history
  activityCount = 0;

  alternativeCount = 0;

  for (int i = 0; i < 4; i++) {
    previousActivities[i] = "";
  }

  activity = "";

  recommendationAvailable = false;

  // Determine break duration
  if (completedSessions % 4 == 0) {

    currentPhase = LONG_REST;

    currentBreakDuration = 15;

    remainingTime = LONG_BREAK;

  } else {

    currentPhase = SHORT_REST;

    currentBreakDuration = 5;

    remainingTime = SHORT_BREAK;

  }

  Serial.println("Study completed!");
  Serial.println("Break started");

  // Start countdown BEFORE network requests
  timerRunning = true;

  lastTimerUpdate = millis();

  displayTimer();

  // Fetch weather and recommendation
  fetchWeather();

  getRecommendation(currentBreakDuration);

  displayTimer();
}

// ==================================================
// 20. FINISH BREAK
// ==================================================

void finishBreak() {

  timerRunning = false;

  // Return to study
  currentPhase = STUDY;

  remainingTime = STUDY_TIME;
  resetStats();

  seenPerson = false;
  personPresent = false;

  // Clear recommendation
  activity = "";

  recommendationAvailable = false;

  Serial.println("Break finished!");

  // Request next study session; sensors determine whether it runs.
  studyRequested = true;
  checkStudySensors();

  lastTimerUpdate = millis();

  displayTimer();
}

// ==================================================
// 21. UPDATE TIMER
// ==================================================

void updateTimer() {

  if (!timerRunning) return;

  unsigned long currentTime = millis();

  unsigned long elapsed =
    currentTime - lastTimerUpdate;

  lastTimerUpdate = currentTime;

  // Check whether phase has ended
  if (elapsed >= remainingTime) {

    remainingTime = 0;

    timerRunning = false;

    if (currentPhase == STUDY) {

      completedSessions++;
      showCompletion();
      beginBreak();

    } else {

      finishBreak();

    }

    return;
  }

  // Update countdown
  remainingTime -= elapsed;

  // Refresh display once per second
  if (
    currentTime - lastDisplayUpdate >= 1000
  ) {

    lastDisplayUpdate = currentTime;

    updateCountdown();

  }
}

// ==================================================
// 22. BUTTON INTERRUPTS
// ==================================================

void IRAM_ATTR pressedLeftButton() {

  leftButtonPressed = true;

}

void resetCurrentTimer() {
  if (currentPhase == STUDY) resetStats();
  studyRequested = false;
   timerRunning = false;
   remainingTime = currentPhase == STUDY ? STUDY_TIME :
                   currentPhase == SHORT_REST ? SHORT_BREAK : LONG_BREAK;
   lastTimerUpdate = millis();
   lastDisplayUpdate = lastTimerUpdate;
   displayTimer();
}

void handleRightButton() {
   unsigned long now = millis();
   bool raw = digitalRead(BUTTON_RIGHT);
   if (raw != rightRaw) {
     rightRaw = raw;
     rightChangedAt = now;
   }
   if (raw != rightStable && now - rightChangedAt >= 30) {
     rightStable = raw;
     if (rightStable == LOW) {
       rightDownAt = now;
       rightLongHandled = false;
     } else if (!rightLongHandled) {
       if (now - rightDownAt >= LONG_PRESS_TIME) resetCurrentTimer();
       else getAnotherActivity();
     }
   }
   if (rightStable == LOW && raw == LOW && !rightLongHandled &&
       now - rightDownAt >= LONG_PRESS_TIME) {
     rightLongHandled = true;
     resetCurrentTimer();
   }
}

void loop() {
   updateTimer();
   checkStudySensors();
   unsigned long now = millis();
   if (leftButtonPressed) {
     leftButtonPressed = false;
     if (now - lastLeftPress >= DEBOUNCE_TIME) {
       lastLeftPress = now;
       startPauseTimer();
     }
   }
   handleRightButton();
}