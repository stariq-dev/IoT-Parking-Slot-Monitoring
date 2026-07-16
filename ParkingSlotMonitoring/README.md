# 🚗 IoT Parking Slot Monitoring System

An ESP32-S3-based smart parking system that monitors parking slot occupancy in real time using ultrasonic sensors and displays live information on an LCD and the Blynk IoT platform.

## Features

- Real-time parking slot monitoring
- ESP32-S3 Dev Module
- HC-SR04 Ultrasonic Sensors
- Servo motor controlled gate
- 16x2 I2C LCD display
- Blynk Mobile App integration
- Blynk Web Dashboard
- Automatic slot counting
- Gate opens and closes automatically
- Displays Available, Occupied and Full status
- Wi-Fi based remote monitoring

## Hardware Used

- ESP32-S3 Dev Module
- HC-SR04 Ultrasonic Sensors
- Servo Motor
- 16x2 I2C LCD
- Breadboard
- Jumper Wires
- USB Cable

## Software

- Arduino IDE
- ESP32 Board Package
- Blynk IoT
- GitHub

## Libraries

- Blynk
- ESP32Servo
- LiquidCrystal_I2C
- Wire

## Working

1. Vehicle approaches entry.
2. Ultrasonic sensor detects vehicle.
3. Servo gate opens automatically.
4. Slot count decreases.
5. LCD updates instantly.
6. Data is sent to Blynk.
7. Exit sensor increases available slots.
8. If all slots are occupied, LCD displays **FULL**.

## Future Improvements

- RFID Authentication
- Number Plate Recognition
- Firebase Database
- Mobile Notifications
- Cloud Analytics

## Author

Muhammad Shahbaz
BS Computer Systems
Riphah International University
