/***************************************************************************
 *  Hardware
 *  -------------------------------------------------------
 *  ESP32-S3 Dev Module
 *  16x2 I2C LCD
 *  HC-SR04 Entry Sensor
 *  HC-SR04 Exit Sensor
 *  Servo Motor
 ***************************************************************************/

#define BLYNK_TEMPLATE_ID   "TMPL6obgkxVYs"
#define BLYNK_TEMPLATE_NAME "IOT Parking Slot Monitoring Ultrasonic"
#define BLYNK_AUTH_TOKEN    "YOUR_BLYNK_AUTH_TOKEN"

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

/*****************************************************************
                        PIN CONFIGURATION
******************************************************************/

#define SDA_PIN             9
#define SCL_PIN             8

#define ENTRY_TRIG          3
#define ENTRY_ECHO          4

#define EXIT_TRIG           10
#define EXIT_ECHO           11

#define SERVO_PIN           40

/*****************************************************************
                    BLYNK / WIFI CREDENTIALS
******************************************************************/

char ssid[] = "YOUR_WIFI_NAME";
char pass[] = "YOUR_WIFI_PASSWORD";

/*****************************************************************
                        LCD CONFIGURATION
******************************************************************/

LiquidCrystal_I2C lcd(0x27,16,2);

/*****************************************************************
                        SERVO CONFIGURATION
******************************************************************/

Servo gateServo;

/*****************************************************************
                        PARKING SETTINGS
******************************************************************/

const byte TOTAL_SPACES = 3;

int availableSpaces = TOTAL_SPACES;

/*****************************************************************
                    BLYNK VIRTUAL PIN MAPPING
******************************************************************/

#define VPIN_LED1          V0
#define VPIN_LED2          V1
#define VPIN_AVAILABLE     V2
#define VPIN_OCCUPIED      V3
#define VPIN_TOTAL_SLOTS   V4
#define VPIN_GATE_STATUS   V5
#define VPIN_LED3          V6

/*****************************************************************
                        SERVO SETTINGS
******************************************************************/

const int GATE_OPEN_ANGLE  = 0;
const int GATE_CLOSE_ANGLE = 90;

int currentGateAngle = GATE_CLOSE_ANGLE;

/*****************************************************************
                     ULTRASONIC SETTINGS
******************************************************************/

const int DETECT_DISTANCE = 18;

const unsigned long PULSE_TIMEOUT = 10000;

/*****************************************************************
                     TIMER SETTINGS
******************************************************************/

unsigned long currentMillis = 0;

unsigned long previousSensorMillis = 0;

unsigned long previousServoMillis = 0;

unsigned long previousLCDMillis = 0;

unsigned long stateTimer = 0;

/*****************************************************************
                    SENSOR READINGS
******************************************************************/

int entryDistance = 150;

int exitDistance = 150;

/*****************************************************************
                    SENSOR STATUS
******************************************************************/

bool entryDetected = false;

bool exitDetected = false;

bool previousEntry = false;

bool previousExit = false;

/*****************************************************************
                    SERVO STATUS
******************************************************************/

bool gateOpened = false;

/*****************************************************************
                    LCD UPDATE FLAG
******************************************************************/

bool lcdNeedRefresh = true;

/*****************************************************************
                    SYSTEM STATES
******************************************************************/

enum ParkingState
{
    SYSTEM_IDLE,

    ENTRY_DETECTED,

    OPEN_GATE_ENTRY,

    WAIT_ENTRY_PASS,

    ENTRY_COMPLETE,

    EXIT_DETECTED,

    OPEN_GATE_EXIT,

    WAIT_EXIT_PASS,

    EXIT_COMPLETE,

    CLOSE_GATE,

    PARKING_FULL
};

ParkingState currentState = SYSTEM_IDLE;

/*****************************************************************
                    FUNCTION PROTOTYPES
******************************************************************/

void readSensors();

int readUltrasonic(int trigPin,int echoPin);

void updateStateMachine();

void updateLCD();

void displayWelcome();

void displayParking();

void displayFull();

void displayEntry();

void displayExit();

void openGate();

void closeGate();

void moveServoSmooth(int targetAngle);

void vehicleEntered();

void vehicleExited();

void printDebug();

bool isEntryVehicle();

bool isExitVehicle();

void clearFlags();

/*****************************************************************
                            SETUP
******************************************************************/

void setup()
{

    Serial.begin(115200);

    Wire.begin(SDA_PIN,SCL_PIN);

    lcd.init();

    lcd.backlight();

    pinMode(ENTRY_TRIG,OUTPUT);

    pinMode(ENTRY_ECHO,INPUT);

    pinMode(EXIT_TRIG,OUTPUT);

    pinMode(EXIT_ECHO,INPUT);

    gateServo.setPeriodHertz(50);

    gateServo.attach(SERVO_PIN,500,2400);

    gateServo.write(GATE_CLOSE_ANGLE);

    currentGateAngle = GATE_CLOSE_ANGLE;

    displayWelcome();

    delay(2000);

    lcd.clear();

    lcdNeedRefresh = true;

    // Connect to WiFi and Blynk Cloud
    Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

    // Push initial status to the Blynk dashboard
    updateBlynk();

}

/*****************************************************************
                        MAIN LOOP
******************************************************************/

void loop()
{

    Blynk.run();

    currentMillis = millis();

    // Read ultrasonic sensors every 60 ms
    if (currentMillis - previousSensorMillis >= 60)
    {
        previousSensorMillis = currentMillis;

        readSensors();

        printDebug();
    }

    // Update State Machine
    updateStateMachine();

    // Refresh LCD only when needed
    if (lcdNeedRefresh)
    {
        updateLCD();
        lcdNeedRefresh = false;
    }

}

/*****************************************************************
                FINITE STATE MACHINE
******************************************************************/

void updateStateMachine()
{

    switch(currentState)
    {

        /******************************************************
                            IDLE
        ******************************************************/

        case SYSTEM_IDLE:

            if(availableSpaces <= 0)
            {
                currentState = PARKING_FULL;
                lcdNeedRefresh = true;
                break;
            }

            if(isEntryVehicle())
            {
                currentState = ENTRY_DETECTED;
                stateTimer = millis();
                lcdNeedRefresh = true;
                break;
            }

            if(isExitVehicle())
            {
                currentState = EXIT_DETECTED;
                stateTimer = millis();
                lcdNeedRefresh = true;
                break;
            }

        break;

        /******************************************************
                        ENTRY DETECTED
        ******************************************************/

        case ENTRY_DETECTED:

            if(millis() - stateTimer >= 300)
            {

                if(entryDetected)
                {
                    currentState = OPEN_GATE_ENTRY;
                    lcdNeedRefresh = true;
                }
                else
                {
                    currentState = SYSTEM_IDLE;
                }

            }

        break;

        /******************************************************
                        OPEN ENTRY GATE
        ******************************************************/

        case OPEN_GATE_ENTRY:

            openGate();

            currentState = WAIT_ENTRY_PASS;

            stateTimer = millis();

            lcdNeedRefresh = true;

        break;

        /******************************************************
                     WAIT ENTRY PASS
        ******************************************************/

        case WAIT_ENTRY_PASS:

            if(exitDetected)
            {
                currentState = ENTRY_COMPLETE;
                lcdNeedRefresh = true;
            }

            if(millis()-stateTimer > 2000)
            {
                currentState = CLOSE_GATE;
            }

        break;

        /******************************************************
                    ENTRY COMPLETE
        ******************************************************/

        case ENTRY_COMPLETE:

            vehicleEntered();

            currentState = CLOSE_GATE;

            stateTimer = millis();

            lcdNeedRefresh = true;

        break;

        /******************************************************
                        EXIT DETECTED
        ******************************************************/

        case EXIT_DETECTED:

            if(millis()-stateTimer>=300)
            {

                if(exitDetected)
                {
                    currentState = OPEN_GATE_EXIT;
                    lcdNeedRefresh = true;
                }
                else
                {
                    currentState = SYSTEM_IDLE;
                }

            }

        break;

        /******************************************************
                    OPEN EXIT GATE
        ******************************************************/

        case OPEN_GATE_EXIT:

            openGate();

            currentState = WAIT_EXIT_PASS;

            stateTimer = millis();

            lcdNeedRefresh = true;

        break;

        /******************************************************
                     WAIT EXIT PASS
        ******************************************************/

        case WAIT_EXIT_PASS:

            if(entryDetected)
            {
                currentState = EXIT_COMPLETE;
                lcdNeedRefresh = true;
            }

            if(millis()-stateTimer>2000)
            {
                currentState = CLOSE_GATE;
            }

        break;

        /******************************************************
                    EXIT COMPLETE
        ******************************************************/

        case EXIT_COMPLETE:

            vehicleExited();

            currentState = CLOSE_GATE;

            stateTimer = millis();

            lcdNeedRefresh = true;

        break;

        /******************************************************
                        CLOSE GATE
        ******************************************************/

        case CLOSE_GATE:

            closeGate();

            clearFlags();

            currentState = SYSTEM_IDLE;

            lcdNeedRefresh = true;

        break;

        /******************************************************
                     PARKING FULL
        ******************************************************/

        case PARKING_FULL:

            if(availableSpaces > 0)
            {
                currentState = SYSTEM_IDLE;
                lcdNeedRefresh = true;
            }

            if(isExitVehicle())
            {
                currentState = EXIT_DETECTED;
                lcdNeedRefresh = true;
            }

        break;

    }

}

/*****************************************************************
                    READ BOTH SENSORS
******************************************************************/

void readSensors()
{

    entryDistance = readUltrasonic(ENTRY_TRIG, ENTRY_ECHO);

    exitDistance  = readUltrasonic(EXIT_TRIG, EXIT_ECHO);

    previousEntry = entryDetected;
    previousExit  = exitDetected;

    entryDetected = (entryDistance <= DETECT_DISTANCE);

    exitDetected  = (exitDistance <= DETECT_DISTANCE);

}

/*****************************************************************
                READ ULTRASONIC DISTANCE
******************************************************************/

int readUltrasonic(int trigPin, int echoPin)
{

    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);

    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);

    digitalWrite(trigPin, LOW);

    long duration = pulseIn(echoPin, HIGH, PULSE_TIMEOUT);

    if(duration == 0)
        return 999;

    return duration / 58;

}

/*****************************************************************
                    ENTRY VEHICLE DETECTION
******************************************************************/

bool isEntryVehicle()
{

    if(entryDetected && !exitDetected)
        return true;

    return false;

}

/*****************************************************************
                    EXIT VEHICLE DETECTION
******************************************************************/

bool isExitVehicle()
{

    if(exitDetected && !entryDetected)
        return true;

    return false;

}

/*****************************************************************
                    VEHICLE ENTERED
******************************************************************/

void vehicleEntered()
{

    if(availableSpaces > 0)
    {
        availableSpaces--;

        Serial.println();
        Serial.println("Vehicle Entered");
        Serial.print("Available Spaces : ");
        Serial.println(availableSpaces);

        updateBlynk();
    }

}

/*****************************************************************
                    VEHICLE EXITED
******************************************************************/

void vehicleExited()
{

    if(availableSpaces < TOTAL_SPACES)
    {
        availableSpaces++;

        Serial.println();
        Serial.println("Vehicle Exited");
        Serial.print("Available Spaces : ");
        Serial.println(availableSpaces);

        updateBlynk();
    }

}

/*****************************************************************
                        OPEN GATE
******************************************************************/

void openGate()
{

    if(gateOpened)
        return;

    moveServoSmooth(GATE_OPEN_ANGLE);

    gateOpened = true;

    updateBlynk();

}

/*****************************************************************
                        CLOSE GATE
******************************************************************/

void closeGate()
{

    if(!gateOpened)
        return;

    moveServoSmooth(GATE_CLOSE_ANGLE);

    gateOpened = false;

    updateBlynk();

}

/*****************************************************************
                    SMOOTH SERVO MOVEMENT
******************************************************************/

void moveServoSmooth(int targetAngle)
{

    if(currentGateAngle < targetAngle)
    {

        for(int angle = currentGateAngle; angle <= targetAngle; angle++)
        {

            gateServo.write(angle);

            delay(12);

        }

    }
    else
    {

        for(int angle = currentGateAngle; angle >= targetAngle; angle--)
        {

            gateServo.write(angle);

            delay(12);

        }

    }

    currentGateAngle = targetAngle;

}

/*****************************************************************
                    LCD UPDATE FUNCTION
******************************************************************/

void updateLCD()
{

    switch(currentState)
    {

        case SYSTEM_IDLE:
            displayParking();
        break;

        case ENTRY_DETECTED:
        case OPEN_GATE_ENTRY:
        case WAIT_ENTRY_PASS:
        case ENTRY_COMPLETE:
            displayEntry();
        break;

        case EXIT_DETECTED:
        case OPEN_GATE_EXIT:
        case WAIT_EXIT_PASS:
        case EXIT_COMPLETE:
            displayExit();
        break;

        case PARKING_FULL:
            displayFull();
        break;

        default:
            displayParking();
        break;

    }

}

/*****************************************************************
                    WELCOME SCREEN
******************************************************************/

void displayWelcome()
{

    lcd.clear();

    lcd.setCursor(0,0);
    lcd.print(" SMART PARKING ");

    lcd.setCursor(0,1);
    lcd.print(" Initializing ");

}

/*****************************************************************
                    NORMAL DISPLAY
******************************************************************/

void displayParking()
{

    lcd.clear();

    lcd.setCursor(0,0);
    lcd.print("Parking System");

    lcd.setCursor(0,1);
    lcd.print("Free: ");

    lcd.print(availableSpaces);

    lcd.print("/");

    lcd.print(TOTAL_SPACES);

}

/*****************************************************************
                    ENTRY DISPLAY
******************************************************************/

void displayEntry()
{

    lcd.clear();

    lcd.setCursor(0,0);
    lcd.print("Vehicle Entry");

    lcd.setCursor(0,1);

    if(gateOpened)
        lcd.print("Gate Open");
    else
        lcd.print("Opening Gate");

}

/*****************************************************************
                    EXIT DISPLAY
******************************************************************/

void displayExit()
{

    lcd.clear();

    lcd.setCursor(0,0);
    lcd.print("Vehicle Exit");

    lcd.setCursor(0,1);

    if(gateOpened)
        lcd.print("Gate Open");
    else
        lcd.print("Opening Gate");

}

/*****************************************************************
                    PARKING FULL
******************************************************************/

void displayFull()
{

    lcd.clear();

    lcd.setCursor(0,0);
    lcd.print(" PARKING FULL ");

    lcd.setCursor(0,1);
    lcd.print("Wait For Exit");

}

/*****************************************************************
                    CLEAR SENSOR FLAGS
******************************************************************/

void clearFlags()
{

    entryDetected = false;
    exitDetected = false;

    previousEntry = false;
    previousExit = false;

}

/*****************************************************************
                    SERIAL DEBUG
******************************************************************/

void printDebug()
{

    static unsigned long lastPrint = 0;

    if(millis() - lastPrint < 500)
        return;

    lastPrint = millis();

    Serial.println("--------------------------------");

    Serial.print("Entry Distance : ");
    Serial.print(entryDistance);
    Serial.println(" cm");

    Serial.print("Exit Distance  : ");
    Serial.print(exitDistance);
    Serial.println(" cm");

    Serial.print("Entry Detect   : ");
    Serial.println(entryDetected);

    Serial.print("Exit Detect    : ");
    Serial.println(exitDetected);

    Serial.print("Free Spaces    : ");
    Serial.println(availableSpaces);

    Serial.print("Gate Open      : ");
    Serial.println(gateOpened);

    Serial.print("Current State  : ");
    Serial.println((int)currentState);

    Serial.println("--------------------------------");

}

/*****************************************************************
                    RESET SYSTEM
******************************************************************/

void resetSystem()
{

    clearFlags();

    currentState = SYSTEM_IDLE;

    gateOpened = false;

    lcdNeedRefresh = true;

}

/*****************************************************************
                SAFETY CHECK FUNCTION
******************************************************************/

bool systemHealthy()
{

    if(entryDistance < 0 || exitDistance < 0)
        return false;

    if(entryDistance > 50)
        entryDistance = 150;

    if(exitDistance > 50)
        exitDistance = 150;

    return true;

}

/*****************************************************************
                    SERIAL REPORT
******************************************************************/

void printParkingReport()
{

    Serial.println();
    Serial.println("========== SMART PARKING ==========");

    Serial.print("Total Spaces     : ");
    Serial.println(TOTAL_SPACES);

    Serial.print("Available Spaces : ");
    Serial.println(availableSpaces);

    Serial.print("Occupied Spaces  : ");
    Serial.println(TOTAL_SPACES - availableSpaces);

    Serial.print("Entry Distance   : ");
    Serial.print(entryDistance);
    Serial.println(" cm");

    Serial.print("Exit Distance    : ");
    Serial.print(exitDistance);
    Serial.println(" cm");

    Serial.print("Gate Status      : ");

    if(gateOpened)
        Serial.println("OPEN");
    else
        Serial.println("CLOSED");

    Serial.println("===================================");
    Serial.println();

}

/*****************************************************************
                OPTIONAL BLYNK UPDATE
******************************************************************/

void updateBlynk()
{

    int occupiedSpaces = TOTAL_SPACES - availableSpaces;

    // Available / Occupied / Total Slots gauges
    Blynk.virtualWrite(VPIN_AVAILABLE, availableSpaces);
    Blynk.virtualWrite(VPIN_OCCUPIED, occupiedSpaces);
    Blynk.virtualWrite(VPIN_TOTAL_SLOTS, TOTAL_SPACES);

    // Gate Status LED
    Blynk.virtualWrite(VPIN_GATE_STATUS, gateOpened ? 1 : 0);

    // LED1 / LED2 / LED3 reflect occupied count (no individual slot sensors)
    Blynk.virtualWrite(VPIN_LED1, (occupiedSpaces >= 1) ? 1 : 0);
    Blynk.virtualWrite(VPIN_LED2, (occupiedSpaces >= 2) ? 1 : 0);
    Blynk.virtualWrite(VPIN_LED3, (occupiedSpaces >= 3) ? 1 : 0);

}

/*****************************************************************
                    END OF PROJECT
******************************************************************/
