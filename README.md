# ESP32 Charge-Discharge Monitoring System
A battery charge-discharge monitoring system based on ESP32 and INA226.

## Features
- Measure voltage and current via INA226
- Real-time data display on Web page
- Voltage & current curve plotting
- Data recording and CSV download
- Historical data viewing

## Hardware
- ESP32 (C3 / S3 compatible)
- INA226 current sensor
- Shunt resistor (adjust value in code)

## Wiring
- I2C SDA, SCL: configure according to your board
- INA226 I2C address: `0x40` (default)

## Dependencies
- Rob Tillaart INA226 library
- ESP32 Arduino core

## Usage
1. Install required libraries in Arduino IDE
2. Modify WiFi SSID / password in code
3. Adjust shunt resistor and current parameters
4. Compile and upload to ESP32
5. Connect to the same WiFi, open the IP address in browser

## License
MIT License
