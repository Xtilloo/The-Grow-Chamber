# The Grow Chamber

The Grow Chamber is a final project for ECE3710 at Utah State University. The Grow Chamber is an autonomous plant growth chamber specifically designed for mycelium colonization and fruiting. The Grow Chamber is interfaced through a 240x320 LCD touch screen, to allow users to monitor telemetry values in their chamber, and configure settings like temperature, soil moisture, and carbon dioxide gas levels. The system interfaces sensors with an STM32L476 microcontroller, and receives sensor inputs for temperature, humidity, carbon dioxide gas, and soil moisture. The Grow Chamber autonomously maintains its environment based on the sensor readings and user configuration, and will activate fans for intake and exhaust, heat pads for soil warmth, and humidifiers for soil and air moisture levels.

# Diagram

![Block Diagram of The Grow Chamber](docs/BlockDiagram.png)
