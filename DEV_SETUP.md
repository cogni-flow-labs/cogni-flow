# 🧠 Cogni-Flow Workspace

Welcome to the **Cogni-Flow** development repository! This summer, we are building a web-based productivity dashboard designed to optimize human studying. By processing real-time webcam data via a C++ background engine, our web app will intelligently monitor attention spans, notify users when they get distracted, and help break up "robotic" blank-staring fatigue.

---

## 🛠️ Local Machine Setup Instructions

Follow these exact steps to fork the repository, clone it, and get the development server running locally on your laptop:

### 1. Prerequisites
Ensure you have **Node.js** (LTS version recommended) and **Git** installed on your system. 

### 2. Fork this Repository
Look at the top-right corner of this GitHub page and click the **"Fork"** button. This creates a personal copy of the codebase under your own GitHub account.

### 3. Clone Your Forked Repository
Open your terminal (Windows PowerShell is highly recommended) and clone **your personal fork** (replace `<YOUR_USERNAME>` with your actual GitHub username):
```powershell
git clone https://github.com/<YOUR_USERNAME>/cogni-flow.git
cd cogni-flow

```

### 4. Install Team Dependencies

Pull down the project architecture, including our core React engine and Tailwind CSS v4 hooks:

```powershell
npm install

```

### 5. Boot Up the Environment

Spin up the local compilation server to verify everything works:

```powershell
npm run dev

```

Open your browser and navigate to the local host address provided in your terminal (usually `http://localhost:5173`).

---

## 🚀 Phase 1 Task: Submit Your Onboarding PR

To confirm that your local environment is correctly configured and that you are ready to collaborate using Git forks, execute your first project task below.

### Your Mission:

1. Ensure you are on your local master/main branch.
2. Open this `README.md` file in your text editor.
3. Find the table below and add your details in a new row.
4. Save the file, commit your change, and push it directly to your personal fork on GitHub:
```powershell
git add README.md
git commit -m "chore: add [Your Name] to tech team registry"
git push origin main

```


5. Navigate back to **my original repository page** on GitHub. You will see a green banner pop up saying **"Compare & pull request"**. Click it to send your changes over for my code review!

---

## 👥 Tech Team Registry

| Real Name | GitHub Username | Division Focus |
| --- | --- | --- |
| Sooraj S Kamath | @Sooraj2237 | Tech Lead |
| Shaurya Singh | @ShauryaSingh001 | Tech Follower |
| Kushan Tanwar | @OoSenora | Tech Manager |

## Phase 2: Final Backend Setup and VSCode Extensions

Here is the complete, perfectly ordered, and fully combined setup guide. I have integrated the syncing instructions into the flow and renumbered the phases so your teammates can follow it top-to-bottom without missing a step.

You can copy and paste this entire block directly into your `README.md` file:

---

# 🧠 Cogni-Flow: Neural Feed Architecture Setup Guide

Welcome to the Cogni-Flow repository. This project uses a highly optimized, multi-threaded C++ backend to capture and compress real-time webcam video, broadcasting it via an MJPEG HTTP stream to a React frontend.

Because we are bridging low-level C++ hardware drivers with modern web frameworks on Windows, **you must follow these instructions exactly in order.**

---

### 🛑 Phase 2.0: System Prerequisites

Before you clone the code, ensure your laptop has the core development tools installed. If you miss one of these, the compiler will fail.

1. **Node.js:** (LTS version) for the React frontend.
2. **Git:** For version control.
3. **MinGW-w64 (GCC Compiler):** Install MinGW to `C:\mingw64`. Ensure `C:\mingw64\bin` is added to your system Environment Variables (PATH).

---

### 📥 Phase 2.1: Getting the Code (Forks & Syncing)

Because you are working on a forked version of this repository, you must ensure your fork is perfectly synced with the main Cogni-Flow architecture **before** you start coding or building.

#### If this is your FIRST time downloading the code:

1. Go to your forked repository on GitHub.
2. Click the **"Sync fork"** button near the top right of the code section. If it says "This branch is out of date", click **Update branch**.
3. Open Windows PowerShell and run:
```powershell
# Clone YOUR fork to your laptop
git clone <YOUR_FORK_GITHUB_URL>
cd cogni-flow

```



#### If you ALREADY have the code on your laptop (Your Daily Routine):

Every single time you sit down to work, you must pull the latest changes so you don't accidentally write code over an outdated architecture.

1. Go to your fork on GitHub and click **"Sync fork"** -> **Update branch**.
2. Open PowerShell, navigate to your `cogni-flow` folder, and pull those changes down to your laptop:
```powershell
git status
git pull origin main

```

**NOTE :** The following warning is to be done from next time when we enter proper developing phase and we are making changes to the code.

**⚠️ CRITICAL WARNING:** If a `git pull` updates any C++ files (`engine/main.cpp` or `engine/CMakeLists.txt`), you must re-run the build command!
Drop into your build folder and rebuild it:

```powershell
cd build
cmake --build .

```

---

### 🛠️ Phase 2.2: VS Code Setup

Open VS Code and install these specific extensions to ensure your syntax highlighting and C++ IntelliSense work correctly:

* **C/C++** (by Microsoft)
* **CMake Tools** (by Microsoft)
* **ESLint** (by Microsoft)
* **Tailwind CSS IntelliSense** (by Tailwind Labs)

---

### 📦 Phase 2.3: The C++ Package Manager (vcpkg)

We use `vcpkg` to handle the massive C++ OpenCV libraries. For our hardcoded routing to work, **you must install this exactly in your C: drive root.**

Open **Windows PowerShell as Administrator** and run these commands one by one (_Ensure to have a stable internet connection_):

```powershell
# 1. Clone vcpkg directly into the C: drive
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg

# 2. Navigate into the folder
cd C:\vcpkg

# 3. Bootstrap the executable
.\bootstrap-vcpkg.bat

# 4. Install OpenCV and the Web Server library specifically for MinGW
# NOTE: This step downloads and compiles heavy C++ files. It may take upto an hour based on your internet connection. Let it run!
.\vcpkg install opencv4:x64-mingw-dynamic httplib:x64-mingw-dynamic

```

---

### 🏗️ Phase 2.4: Building the C++ Backend

Now that the compiler and libraries are ready, let's compile the server.

Open a fresh **Windows PowerShell** terminal:

```powershell
# 1. Ensure you are in the project folder
cd cogni-flow

# 2. Create the build directory and move into it
mkdir build
cd build

# 3. Generate the blueprints (Linking vcpkg and our engine folder)
cmake ../engine -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-mingw-dynamic -G "MinGW Makefiles"

# 4. Compile the Native Executable
cmake --build .

```

---

### 🔌 Phase 5: The Hardware Plugin Fix

*(If you skip this step, the executable will either crash instantly or stream a black screen!)*

OpenCV requires its hardware connection plugins to sit in the exact same folder as the `.exe` to successfully talk to your webcam. Run these copy commands inside your `build` folder:

```powershell
# Copy the required dynamic library files into your active build folder
Copy-Item "C:\vcpkg\installed\x64-mingw-dynamic\bin\*.dll" . -Force
Copy-Item "C:\vcpkg\installed\x64-mingw-dynamic\debug\bin\*.dll" . -Force

```

---

### 🚀 Phase 2.66: Launching the Full Stack

#### Terminal 1: The C++ Backend

Inside your `cogni-flow/build` folder, launch the engine:

```powershell
.\cogni_flow_engine.exe

```

*Wait until the terminal says: `--> Camera initialized. Broadcasting live matrix stream...` and your physical webcam light turns on.*

#### Terminal 2: The React Frontend (If not done in Phase 1)

Open a new PowerShell tab, navigate to the root `cogni-flow` folder, and launch the UI:

```powershell
# Install frontend dependencies (only needed the first time)
npm install

# Boot up the Vite development server
npm run dev

```

Open the `localhost` URL provided by Vite in your browser. You should see the Cogni-Flow dashboard with your live webcam feed natively streaming in the center!

---

### 🚑 Troubleshooting

* **Webcam light is on, but the stream is black:** The camera driver is locked. Kill the background process by running `taskkill /F /IM cogni_flow_engine.exe /T` in PowerShell, then restart the `.exe`.
* **CMake says "CMakeLists.txt not found":** Ensure you ran the `cmake` command from *inside* the `build` folder, pointing to `../engine`.
* **Program crashes with a system error popup:** You forgot to run the DLL copy commands in Phase 5. Run them and try again.

## Phase 3 : Frontend (UI) and Backend Engine (AI face detection)

A Frontend UI setup based solely on react and for updating the system to match current node / react pakage requirements, running the following line of code is recommended

```powershell
npm install
```

Now since the video feed is clearly captured and recived in the designated UI field, the engine is improved now to detect faces.

Required libraries to install for mingw setup run the following line of code (in terminal as admin):
```powershell
cd <PATH_TO_VCPKG>
# in my case it is "C:\vcpkg" so i'll be using that from now on. 

.\vcpkg install opencv[contrib]:x64-mingw-dynamic cpp-httplib:x64-mingw-dynamic
```

This can take upto half an hour based on your internet connections. 

Once this is done go ahead to sync your repo with the org repo and come to vscode.
Open in vscode the folder where you locally saved the project and open the intergrated terminal.

### Re-build cmake setup from scratch:

```powershell
# In my case the project path is "D:\Project\cogni-flow" so i'll be using that. You can replace with yours.
# go to the build folder
cd "D:\Project\cogni-flow\build"

# 1. Clear the old cached blueprints
Remove-Item -Recurse -Force CMakeCache.txt
Remove-Item -Recurse -Force CMakeFiles

# come back to the main project folder
cd ..

# 2. Regenerate Makefiles (This will now AUTO-COPY your models!)
cmake ./engine -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-mingw-dynamic -G "MinGW Makefiles"

# 3. Build the Executable
cmake --build .

# 4. Restore the Hardware DLLs from vcpkg
Copy-Item "C:\vcpkg\installed\x64-mingw-dynamic\bin\*.dll" . -Force
Copy-Item "C:\vcpkg\installed\x64-mingw-dynamic\debug\bin\*.dll" . -Force

# 5. Run it
.\cogni_flow_engine.exe
```

If there is know issue then you will be redirected to "http://localhost:5431/stream" via a clickable link (when you press down the `ctrl` key) in your terminal which shows your video stream with a box around your face.