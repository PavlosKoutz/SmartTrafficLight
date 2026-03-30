#include <WiFi.h>
#include <WiFiClient.h>
#include <DHTesp.h>

/* -- Configuration -- */
/* Blynk authentication */
#define BLYNK_TEMPLATE_ID "TMPL4QauAzHfB"
#define BLYNK_TEMPLATE_NAME "Clever Traffic Light"
#define BLYNK_AUTH_TOKEN "ghjzJCGa-t2Z_pFgxKYxyaKDcBLYfF5m"
/* For serial debugging only */ 
#define BLYNK_PRINT Serial
#include <BlynkSimpleEsp32.h>

/* WiFi authentication */
char ssid[] = "Wokwi-GUEST";
char pass[] = "";

/* Automation & Timers */
bool AUTO_SWITCH = false;
int timer = 10; // Initial seconds for light switching
unsigned long currentMillis = 0; // Generic time holder
unsigned long previousMillis = 0; // Previous timer holder
unsigned long previousDistanceMillis = 0; // Previous distance upload timer holder
unsigned long previousTempMillis = 0; // Previous temp upload timer holder
unsigned long previousBuzzerMillis = 0; // Previous buzzer time holder

/* Traffic light states */
enum TRAFFIC_STATE { GREEN, ORANGE, RED, NONE };
TRAFFIC_STATE CURR_TRAFFIC_STATE = NONE;

/* GPIO Pin Mapping */
#define motionPin             16
#define distance_triggerPin   4
#define distance_echoPin      0
#define tempPin               17
#define greenRelayPin         27
#define orangeRelayPin        26
#define redRelayPin           25
#define buttonPin             15
#define buzzerPin             34

/* -- Distance & Motion sensor -- */
int distance = 0;
int distance_threshold = 100;

/* @brief Distance GPIO setup
 *
 * This function is responsible for configuring
 * the GPIO pins for the distance sensor.
 */
void distanceConf() {
  /* Set GPIO pin directions for distance sensor */
  pinMode(distance_echoPin, INPUT);
  pinMode(distance_triggerPin, OUTPUT);
}

/* @brief Distance measurement
 *
 * This function is responsible for measuring
 * the distance using the distance sensor.
 */
void distancePing() {
  digitalWrite(distance_triggerPin, LOW);
  delayMicroseconds(2);
  digitalWrite(distance_triggerPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(distance_triggerPin, LOW);

  int duration = pulseIn(distance_echoPin, HIGH);
  distance = duration*0.034/2;

  Blynk.virtualWrite(V9, distance);
}

/* @brief Violation reporting
 *
 * This function alerts the dashboard user
 * about a possible rule violation.
 */
bool violationReported = false;
void violationReport() {
  if (CURR_TRAFFIC_STATE == RED) {
    bool motion = digitalRead(motionPin);
    if (motion && !violationReported) {
      // Signal for violation
      Blynk.virtualWrite(V13, 1);
      violationReported = true;
    }
    else if (!motion) {
      // Restore signal
      violationReported = false;
      Blynk.virtualWrite(V13, 0);
    }
  }
}

/* -- Temperature sensor -- */
DHTesp dht;

float temperature = 0;
float humidity = 0;
int temp_threshold = 40;

/* @brief Temp measurement
 *
 * This function is responsible for measuring
 * the temperature and humidity.
 */
void sendDHTData() {
  float temperature = dht.getTemperature();
  float humidity = dht.getHumidity();
  
  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("Failed to read from DHT sensor!");
    return;
  }

  Blynk.virtualWrite(V7, temperature);
  Blynk.virtualWrite(V8, humidity);
}

/* -- Relays -- */
/* @brief Relay GPIO setup
 *
 * This function is responsible for configuring
 * the GPIO pins for relays.
 */
void relayConf() {
  pinMode(greenRelayPin, OUTPUT);
  pinMode(orangeRelayPin, OUTPUT);
  pinMode(redRelayPin, OUTPUT);
}

/* @brief Relay state switching
 *
 * This function is responsible for changing
 * the state from a specific relay.
 */
void switchRelay(TRAFFIC_STATE state) {
  switch(state) {
    case GREEN:
      digitalWrite(greenRelayPin, !digitalRead(greenRelayPin));
      Blynk.virtualWrite(V0, digitalRead(greenRelayPin));
      CURR_TRAFFIC_STATE = GREEN;
      break;
    case ORANGE:
      digitalWrite(orangeRelayPin, !digitalRead(orangeRelayPin));
      Blynk.virtualWrite(V1, digitalRead(orangeRelayPin));
      CURR_TRAFFIC_STATE = ORANGE;
      break;
    case RED:
      digitalWrite(redRelayPin, !digitalRead(redRelayPin));
      Blynk.virtualWrite(V2, digitalRead(redRelayPin));
      CURR_TRAFFIC_STATE = RED;
    default:
      break;
  }
}

/* @brief Traffic light switching
 *
 * This function is responsible for changing
 * the state of the whole traffic light.
 */
void switchTrafficLight() {
  if (CURR_TRAFFIC_STATE == GREEN) {
    switchRelay(GREEN);
    switchRelay(ORANGE);
    delay(3000);
    switchRelay(ORANGE);
    switchRelay(RED);
  } else if (CURR_TRAFFIC_STATE == RED) {
    switchRelay(RED);
    switchRelay(GREEN);
  } else if (CURR_TRAFFIC_STATE == NONE) {
    /* Handle case where all leds are off */
    switchRelay(RED); // Default is red light
  }
  
  previousMillis = millis(); /* Reset auto timer */
}

/* -- Blynk related -- */
/* @brief State synchronization 
 *
 * This function is responsible for keeping local
 * variables in sync with BLYNK.
 */
BLYNK_CONNECTED()
{
  /* Synchronize states */
  Blynk.syncVirtual(V5); // Auto switch
  Blynk.syncVirtual(V6); // Auto timer (max)
  Blynk.syncVirtual(V11); // Temp threshold
  Blynk.syncVirtual(V12); // Distance threshold
  Blynk.virtualWrite(V0, digitalRead(greenRelayPin));
  Blynk.virtualWrite(V1, digitalRead(orangeRelayPin));
  Blynk.virtualWrite(V2, digitalRead(redRelayPin));
}

/* @brief STOP button 
 *
 * This function is responsible for triggering the
 * RED light manually.
 */
BLYNK_WRITE(V3)
{
  /* Check if the light is green when "STOP button" is pressed */
  if (CURR_TRAFFIC_STATE == GREEN) {
    switchTrafficLight();
    previousMillis = millis(); /* Reset auto timer */
  }
}

/* @brief GO button 
 *
 * This function is responsible for triggering the
 * GREEN light manually.
 */
BLYNK_WRITE(V4)
{
  /* Check if the light is green when "GO button" is pressed */
  if (CURR_TRAFFIC_STATE == RED) {
    switchTrafficLight();
    previousMillis = millis(); /* Reset auto timer */
  }
}

/* @brief Automatic switch 
 *
 * This function is responsible for updating the
 * local variable AUTO_SWITCH. 
 */
BLYNK_WRITE(V5) {
  /* Turn on / off automatic light switching */
  if(param.asInt() == 1) {
    AUTO_SWITCH = true;
    Blynk.virtualWrite(V5, 1);
  } else {
    AUTO_SWITCH = false;
    Blynk.virtualWrite(V5, 0);
  }
}

/* @brief Auto timer max seconds 
 *
 * This function is responsible for updating the
 * local variable timer. 
 */
BLYNK_WRITE(V6) {
  /* Make sure timer number is be between 1 - 60 seconds */
  int value = param.asInt();
  if (value > 60 || value <= 0) {
    value = 60;
  }

  timer = value;
}

/* @brief Temperature threshold slider 
 *
 * This function is responsible for updating the
 * local variable temp_threshold. 
 */
BLYNK_WRITE(V11) {
  /* Make sure temp thres number is be between 1 - 80 degrees */
  int value = param.asInt();
  if (value > 80 || value <= 0) {
    value = 80;
  }

  temp_threshold = value;
}

/* @brief Distance threshold slider 
 *
 * This function is responsible for updating the
 * local variable distance_threshold. 
 */
BLYNK_WRITE(V12) {
  /* Make sure dist threshold is be between 1 - 400 cm */
  int value = param.asInt();
  if (value > 400 || value <= 0) {
    value = 400;
  }

  distance_threshold = value;
}

/* @brief Buzzer beeper
 *
 * This function is responsible for handling
 * the buzzer.
 */
void buzzer_function() {
  /* When the light is green beep for 0.5sec every 0.2sec */
  if (CURR_TRAFFIC_STATE == GREEN) {
      currentMillis = millis();
      if((currentMillis - previousBuzzerMillis) > (0.5 * 1000)) {
        previousMillis = millis();
        tone(buzzerPin, 500);
        delay(200);
        noTone(buzzerPin);
      }
  }
}

/* -- Main functions -- */
void setup() {
  /* Initialize serial */
  Serial.begin(115200);  

  /* Initialize generic GPIO */
  pinMode(buzzerPin, OUTPUT);
  pinMode(buttonPin, INPUT_PULLUP);

  /* Initialize sensors */
  pinMode(motionPin, INPUT);
  dht.setup(tempPin, DHTesp::DHT22);
  relayConf();
  distanceConf();

  /* Give some time to stabilize sensor data */
  delay(1000);

  /* Initialize blynk */
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  /* Set to default state (red) */
  switchTrafficLight();
}

void loop() {
  /* Wait if the temperature is too high for the system */
  temperature = dht.getTemperature();
  if (temperature > temp_threshold) {
    Serial.println("Temperature too high! Waiting...");

    delay(1000);
    return;  // Skip the rest of loop
  }

  /* Enable automatic switching */
  if (AUTO_SWITCH == true) {
      currentMillis = millis();
      if((currentMillis - previousMillis) > (timer * 1000)) {
        previousMillis = millis();
        switchTrafficLight();
      }
  }

  /* Send temperature data every 2 seconds */
  currentMillis = millis();
  if((currentMillis - previousTempMillis) > (2 * 1000)) {
    previousTempMillis = millis();
    sendDHTData();
  }

  /* Send distance data every 0.5 seconds */
  currentMillis = millis();
  if((currentMillis - previousDistanceMillis) > (0.5 * 1000)) {
    previousDistanceMillis = millis();
    Blynk.virtualWrite(V10, digitalRead(motionPin));
    distancePing();
  }

  /* If there is no traffic and the button is pressed, change the traffic light to RED */
  if ((digitalRead(buttonPin) == 0) && (distance > distance_threshold) && (digitalRead(motionPin) == 0)) {
    if (CURR_TRAFFIC_STATE == GREEN) {
      switchTrafficLight();
    }
  }

  violationReport();

  Blynk.run();
  delay(50); // Added to reduce stress on wokwi simulations
}