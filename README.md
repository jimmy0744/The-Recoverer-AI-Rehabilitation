# DEMO VIDEO(Youtube)
https://youtu.be/1XSnx6lTtWQ

---

# The Recoverer

An AI-assisted home rehabilitation system for elderly rehabilitation using surface EMG (sEMG), embedded systems, and real-time data transmission.

> This repository contains the embedded communication module of **The Recoverer**, responsible for receiving EMG data from the TriAnswer sensor through ESP32 BLE communication and forwarding it to the Nuvoton NuMaker M55M1 platform via UART.

---

# Project Overview

As Taiwan enters a super-aged society, home rehabilitation has become increasingly important. The Recoverer aims to improve rehabilitation efficiency by integrating wearable sEMG sensing, embedded systems, and intelligent rehabilitation technologies.

This repository focuses on the embedded communication layer, providing reliable real-time transmission between the TriAnswer sEMG sensor and the NuMaker M55M1 development board.

---

# System Architecture

```
TriAnswer sEMG Sensor
          │
      Bluetooth BLE
          │
          ▼
        ESP32
   (BLE Receiver)
          │
      UART 115200
          │
          ▼
 NuMaker M55M1
(Data Receiver)
```

---

# Features

- Bluetooth Low Energy (BLE) communication with TriAnswer
- Automatic target device detection and connection
- UART data forwarding between ESP32 and M55M1
- Real-time communication status monitoring
- Embedded firmware implementation using C/C++

---

# Hardware

- TriAnswer sEMG Sensor
- ESP32 Development Board
- Nuvoton NuMaker M55M1
- UART Interface

---

# Software

- C
- C++
- Arduino Framework
- PlatformIO
- NuMicro BSP
- Visual Studio Code

---

# Repository Structure

```
.
├── src/
│   └── main.cpp          # ESP32 BLE Bridge
│
├── m55m1/
│   └── main.c            # M55M1 UART Receiver
│
├── platformio.ini
├── README.md
└── .gitignore
```

---

# Data Flow

```
TriAnswer
     │
     ▼
BLE Advertisement

     │
     ▼
ESP32

     │
Receive BLE Notifications

     │
     ▼
UART Transmission

     │
     ▼
NuMaker M55M1

     │
Receive & Parse Data

     ▼
Application Layer
```

---

# Development Environment

- PlatformIO
- Visual Studio Code
- NuMaker BSP
- ARM Cortex-M55

---

# Future Work

The complete The Recoverer project will continue integrating:

- Real-time fatigue detection
- Posture analysis
- Embedded AI inference
- Personalized rehabilitation guidance
- Tablet application
- Edge AI deployment on M55M1

---

# Team

**The Recoverer**

National Cheng Kung University

- Wei-Chen Huang
- Po-Chun Liu
- Chia-Yu Lin

---

# License

This project is intended for academic research and competition purposes.
