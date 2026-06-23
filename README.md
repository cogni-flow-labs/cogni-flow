# 🧠 Cogni-Flow Workspace

Cogni-Flow is a real-time, privacy-first AI focus tracking application. It utilizes a high-performance C++ backend for computer vision and a sleek React frontend to monitor concentration, detect fatigue, and encourage healthier deep-work sessions.

Everything runs **100% locally** on your machine. No cloud processing, no subscriptions, and zero video data ever leaves your computer.

**NOTE :** Currently supports Windows only.

<p align="center">
  <img width="400" height="225" alt="CogniFlowDemo" src="https://github.com/user-attachments/assets/556a5d4b-33f9-4ba8-85a1-377d16bb2c25"/>
</p>

## ✨ Features

* **One-Click Execution:** The C++ engine natively serves the compiled React web application and automatically launches your browser. No local development servers required for the end user.

* **Dynamic AI Calibration:** The system automatically establishes a custom baseline for your resting posture and eye shape during the first 3 seconds of use.

* **3D Head Pose Estimation:** Uses 68-point facial landmarks and `solvePnP` projection mapping to detect when you are looking away from the screen.

* **Drowsiness & Blink Tracking:** Calculates dynamic Eye Aspect Ratio (EAR) to track blink rates and detect microsleeps/drowsiness.

* **Gaze & "Zone Out" Detection:** Analyzes the variance in your eye movements to detect when you are staring blankly or reading off-screen.

* **Gamified Scoring Engine:** Translates raw AI data into a live "Concentration" and "Fatigue" score.

* **Smart Notifications:** Integrates with Windows/macOS desktop notifications to alert you if your focus drops below 30% for too long.

## 🚀 Quick Start (For End Users)

If you just want to use the application, you don't need to install any programming tools.

1. Go to the [Releases](https://github.com/cogni-flow-labs/cogni-flow/releases) page.

2. Download the latest `CogniFlow_App.zip`.

3. Extract the ZIP file to your Desktop or Documents folder.

4. Double-click **`cogni_flow_engine.exe`**.

5. Your default web browser will automatically open the dashboard. Click **Start** to begin your session!

> **⚠️ Windows SmartScreen Note:**
> Because this is an indie application without a paid corporate certificate, Windows may flag it as "unrecognized." To launch the app, click **More info** on the blue popup, and then click **Run anyway**.

## 🛠️ Development & Building from Source

If you want to modify the code, you will need **Node.js**, **CMake**, **MinGW (GCC)**, and **OpenCV** installed on your Windows machine.

### Project Structure


```

cogni-flow/
├── package.json           # React dependencies
├── src/                   # React frontend code (App.jsx, etc.)
└── engine/
├── CMakeLists.txt     # C++ build configuration
├── main.cpp           # Core AI & Server logic
└── models/            # OpenCV Haar Cascades & LBF models

```

### 1. Build the Frontend (React)

First, compile the React UI into static web files.

```bash
# In the root project directory
npm install
npm run build

```

*This generates a `dist/` folder in the root directory.*

### 2. Build the Backend (C++)

Next, use CMake to compile the C++ engine. CMake is configured to automatically copy your AI models and the React `dist/` folder into the final build directory.

```bash
# Create and enter the build directory
mkdir build
cd build

# Configure CMake (Point it to the engine folder)
cmake -G "MinGW Makefiles" ../engine

# Compile the executable
cmake --build .

```

### 3. Run Locally

Inside your `build/` folder, ensure you have copied the required MinGW/OpenCV `.dll` files (`libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`, and `opencv_world4xx.dll`).

Run the generated `.exe` to start the embedded `httplib` web server and AI video capture loop.

## 🧠 How it Works Under the Hood

Cogni-Flow uses a decoupled microservice architecture, bridged by an embedded HTTP server:

1. **Vision Pipeline:** `main.cpp` uses `cv::VideoCapture` to grab frames. It applies a Haar Cascade to find the face bounding box, and an LBF model to extract 68 facial landmarks.
2. **Data Streaming:** The C++ app spins up an `httplib` server on Port `5431`. It compresses the annotated OpenCV `cv::Mat` frames into JPEGs and streams them to the frontend using the `multipart/x-mixed-replace` (MJPEG) protocol.
3. **State API:** A secondary thread safely shares the live cognitive state (Focus, Distracted, Drowsy) via a thread-safe mutex and exposes it at `/api/focus-state`.
4. **The UI:** The React frontend polls the JSON endpoint at 1Hz to drive the UI logic, manage the cooldown timers, and trigger OS-level notifications, while natively rendering the MJPEG stream inside a standard `<img>` tag.

## 🔮 Future Scope: Advanced Cognitive Modeling

Currently, Concentration and Fatigue are calculated as independent variables based on immediate visual triggers. The next major architectural evolution involves coupling these metrics using continuous mathematical functions to simulate human cognitive endurance more accurately.

### 1. Coupled State Linking
* **Fatigue-Driven Dampening:** Establish an inverse mathematical relationship where the current `Fatigue` value acts as a dampening coefficient on `Concentration` recovery. As fatigue rises, the rate at which focus can be regained will dynamically decelerate.
* **Dynamic Concentration Ceiling:** Implement a threshold function where high baseline fatigue mathematically lowers the absolute maximum `Concentration` score achievable, simulating the inability to reach 100% focus during extended, exhausting sessions.

### 2. Time-Variant Fatigue Curves
* **Exponential Fatigue Accumulation:** Transition the fatigue increment from a linear, flat rate to something like an exponential growth function ($F(t) = a \cdot e^{kt}$). As the `minutesSinceBreak` variable increases, the base rate of fatigue accumulation will naturally accelerate.
* **Logarithmic Break Recovery:** Introduce a logarithmic decay function for rest periods. Short breaks will yield a rapid initial drop in fatigue, but fully resetting the fatigue baseline to zero will require an extended period away from the screen.

## 🔒 Privacy & Data Handling

**Cogni-Flow is strictly a local application.**

* The camera feed is processed exclusively in RAM and is immediately discarded.
* No video, audio, or telemetry data is ever saved to your hard drive.
* No data is ever transmitted over the internet. The backend and frontend communicate exclusively over local loopback (`localhost`).
