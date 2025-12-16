// --- Blynk Configuration ---
#define BLYNK_TEMPLATE_ID "TMPL3szDCLOLm"
#define BLYNK_TEMPLATE_NAME "waste water treatment"
#define BLYNK_AUTH_TOKEN "NasIyMhdLsDKQCYg51jYoh4Xgv5yWNNx"
#include <Arduino.h>
#include <HardwareSerial.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

// --- Blynk Configuration ---
char ssid[] = "POCO M3";
char pass[] = "arul0707";

// --- pH Sensor Configuration ---
HardwareSerial pHSerial(1);
#define PH_RX_PIN 16
#define PH_TX_PIN 17
char receivedData[32];
float pHValue = 0.0;

// --- Turbidity Sensor Configuration ---
#define TURBIDITY_SENSOR_PIN 39

// --- TDS Sensor Configuration ---
#define TDS_SENSOR_PIN 34
float aref = 3.3;
float ecCalibration = 1;
float tds = 0, ec = 0;

void setup() {
    Serial.begin(115200);  

    // Initialize Blynk
    WiFi.begin(ssid, pass);
    Blynk.config(BLYNK_AUTH_TOKEN);
    while (WiFi.status() != WL_CONNECTED) {
        Serial.print(".");
        delay(1000);
    }
    Serial.println("\nConnected to WiFi");
    Blynk.connect();
    
    // Initialize pH Sensor UART
    pHSerial.begin(9600, SERIAL_8N1, PH_RX_PIN, PH_TX_PIN);
    Serial.println("[INIT] pH Sensor initialized");
    
    pinMode(TURBIDITY_SENSOR_PIN, INPUT);
    pinMode(TDS_SENSOR_PIN, INPUT);
    Serial.println("[INIT] Sensors initialized");
}

void loop() {
    Blynk.run(); // Keep Blynk connected
    readPHSensor();
    readTurbiditySensor();
    readTDSSensor();
    delay(2000); // Wait before next cycle
}

// --- Read pH Sensor ---
void readPHSensor() {
    Serial.println("[DEBUG] Attempting to read pH sensor...");
    
    // Wait for data up to 1 second
    unsigned long waitStart = millis();
    while (!pHSerial.available() && (millis() - waitStart < 1000)) {
        delay(10);
    }

    if (pHSerial.available()) {
        Serial.println("[DEBUG] pH data available on serial port");
        int dataIndex = 0;
        unsigned long startTime = millis();

        while (pHSerial.available() && dataIndex < 31) {
            receivedData[dataIndex++] = pHSerial.read();
            delay(2);
            if (millis() - startTime > 500) {
                Serial.println("[DEBUG] pH read timeout");
                break;
            }
        }
        receivedData[dataIndex] = '\0'; // Null-terminate string

        Serial.print("[DEBUG] Raw pH Data: ");
        Serial.println(receivedData);

        Serial.print("[DIAG] pH data as HEX: ");
        for (int i = 0; i < dataIndex; i++) {
            Serial.print("0x");
            Serial.print(receivedData[i], HEX);
            Serial.print(" ");
        }
        Serial.println();

        char* pHStr = strstr(receivedData, "PH:");
        if (pHStr != NULL) {
            pHStr += 3; // Skip "PH:"
            char tempStr[10] = {0};
            int i = 0;
            while (*pHStr != ',' && *pHStr != '\0' && i < 9) {
                tempStr[i++] = *pHStr++;
            }
            tempStr[i] = '\0';
            pHValue = atof(tempStr);

            Serial.print("[DEBUG] Parsed pH Value: ");
            Serial.println(pHValue, 2);
            Serial.println("------------------------");

            if (pHValue < 0.0 || pHValue > 14.0) {
                Serial.println("[ERROR] pH value out of valid range (0-14)");
            } else if (pHValue < 3.0) {
                Serial.println("[WARN] pH value highly acidic (<3)");
            } else if (pHValue > 10.0) {
                Serial.println("[WARN] pH value highly alkaline (>10)");
            }
        } else {
            Serial.println("[ERROR] Could not find 'PH:' in received data");
        }
    } else {
        Serial.println("[ERROR] No pH data available after waiting 1 second");
        Serial.println("[DIAG] Check UART connections on pins 16 (RX) and 17 (TX)");
        Serial.println("[DIAG] Verify pH sensor has power and baud rate is correct");
    }

    Blynk.virtualWrite(V0, pHValue);
}

// --- Read Turbidity Sensor ---
void readTurbiditySensor() {
    Serial.println("[DEBUG] Reading turbidity sensor...");
    
    int readings[5];
    int validReadings = 0;
    
    for (int i = 0; i < 5; i++) {
        readings[i] = analogRead(TURBIDITY_SENSOR_PIN);
        if (readings[i] > 0) validReadings++;
        delay(10);
    }
    
    int rawValue = 0;
    if (validReadings > 0) {
        int sum = 0;
        for (int i = 0; i < 5; i++) {
            sum += readings[i];
        }
        rawValue = sum / 5;
    }
    
    Serial.print("[DEBUG] Turbidity ADC readings: ");
    for (int i = 0; i < 5; i++) {
        Serial.print(readings[i]);
        Serial.print(" ");
    }
    Serial.println();
    
    float voltage = rawValue * (3.3 / 4095.0);
    float turbidity = (voltage * -1120.4) + 5742.3;

    Serial.print("[DEBUG] Turbidity ADC (avg): ");
    Serial.println(rawValue);
    Serial.print("[DEBUG] Turbidity Voltage: ");
    Serial.println(voltage, 3);
    Serial.print("[DEBUG] Calculated NTU: ");
    Serial.println(turbidity, 2);
    
    float alternativeTurbidity = 0;
    if (voltage > 0) {
        alternativeTurbidity = 100 - (voltage * 100 / 3.3);
        Serial.print("[DIAG] Alternative turbidity calculation: ");
        Serial.print(alternativeTurbidity);
        Serial.println(" (percentage)");
        Serial.println("----------------------------------");
    }
    
    if (turbidity < 0) {
        Serial.println("[WARNING] Negative turbidity value calculated");
    }
    if (rawValue > 4000 || rawValue < 100) {
        Serial.println("[WARNING] Turbidity reading outside expected range");
        if (rawValue == 0) {
            Serial.println("[ERROR] Zero reading suggests disconnected sensor or wiring issue");
        }
    }

    Blynk.virtualWrite(V1, turbidity);
}


// --- Read TDS Sensor ---
void readTDSSensor() {
    Serial.println("[DEBUG] Reading TDS sensor...");
    
    int readings[5];
    int validReadings = 0;
    
    for (int i = 0; i < 5; i++) {
        readings[i] = analogRead(TDS_SENSOR_PIN);
        if (readings[i] > 0) validReadings++;
        delay(10);
    }
    
    int rawADC = 0;
    if (validReadings > 0) {
        int sum = 0;
        for (int i = 0; i < 5; i++) {
            sum += readings[i];
        }
        rawADC = sum / 5;
    }

    Serial.print("[DEBUG] TDS ADC readings: ");
    for (int i = 0; i < 5; i++) {
        Serial.print(readings[i]);
        Serial.print(" ");
    }
    Serial.println();

    float rawVoltage = rawADC * aref / 4095.0;
    
    Serial.print("[DEBUG] TDS ADC (avg): ");
    Serial.println(rawADC);
    Serial.print("[DEBUG] Raw TDS Voltage: ");
    Serial.println(rawVoltage, 3);
    Serial.print("[DIAG] Using AREF voltage of: ");
    Serial.print(aref);
    Serial.println("V - adjust if incorrect");

    float offset = 0.14;
    ec = (rawVoltage * ecCalibration) - offset;
    if (ec < 0) {
        Serial.println("[WARNING] EC calculation resulted in negative value, clamping to 0");
        ec = 0;
    }

    tds = (133.42 * pow(ec, 3) - 255.86 * pow(ec, 2) + 857.39 * ec) * 0.5;

    Serial.print("[DEBUG] Calculated EC: ");
    Serial.print(ec, 3);
    Serial.println(" mS/cm");
    
    Serial.print("[DEBUG] Calculated TDS: ");
    Serial.print(tds, 1);
    Serial.println(" ppm");

    if (rawADC == 0) {
        Serial.println("[ERROR] Zero reading suggests disconnected sensor or wiring issue");
    }
    
    if (tds > 3000) {
        Serial.println("[WARNING] TDS value exceeds typical range");
    }

    Blynk.virtualWrite(V2, tds);
}
