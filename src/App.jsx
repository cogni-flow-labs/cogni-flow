import React, { useState, useEffect, useRef } from 'react';

const Workspace = () => {
  // --- TIMER STATE & LOGIC ---
  const [seconds, setSeconds] = useState(0);
  const [isActive, setIsActive] = useState(false);

  // --- REAL ANALYTICS STATE ---
  const [concentration, setConcentration] = useState(85);
  const [fatigue, setFatigue] = useState(12);
  const [minutesSinceBreak, setMinutesSinceBreak] = useState(0);
  const [aiStatus, setAiStatus] = useState("WAITING FOR DATA..."); // Shows raw text from C++

  // Cooldown timer so we don't spam the user with 100 notifications a minute
  const lastNotificationTime = useRef(0);

  // Timer & Break Hook
  useEffect(() => {
    let interval = null;
    if (isActive) {
      interval = setInterval(() => {
        setSeconds((s) => s + 1);
        setMinutesSinceBreak(Math.floor(seconds / 60));
      }, 1000);
    } else {
      clearInterval(interval);
    }
    return () => clearInterval(interval);
  }, [isActive, seconds]);

  // --- THE LIVE C++ DATA FETCHING & SCORING ENGINE ---
  useEffect(() => {
    let apiInterval = null;

    if (isActive) {
      apiInterval = setInterval(async () => {
        try {
          // 1. Fetch real JSON data from your C++ Engine
          const response = await fetch('http://localhost:5431/api/focus-state');
          if (!response.ok) throw new Error("Network response was not ok");
          const data = await response.json();
          const currentStatus = data.status;
          
          setAiStatus(currentStatus);

          // 2. The Point System Logic
          setConcentration((prev) => {
            let newScore = prev;

            if (currentStatus === "FOCUSED") {
              newScore = Math.min(100, prev + 2); // Regain 2 points
            } 
            else if (currentStatus === "DISTRACTED: LOOKING AWAY") {
              newScore = Math.max(0, prev - 4); // Lose 4 points
            } 
            else if (currentStatus === "DISTRACTED: ZONING OUT") {
              newScore = Math.max(0, prev - 3); // Lose 3 points
            } 
            else if (currentStatus === "DISTRACTED: DROWSY") {
              newScore = Math.max(0, prev - 6); // Heavy penalty! Lose 6 points
            } 
            else if (currentStatus === "DISTRACTED: READING OFF-SCREEN") {
              newScore = Math.max(0, prev - 2); // Minor penalty
            }

            // 3. Desktop Notification Trigger (Triggers if below 30%)
            if (newScore < 30) {
              const now = Date.now();
              // Only send a notification if 2 minutes (120000ms) have passed since the last one
              if (now - lastNotificationTime.current > 120000) {
                if (Notification.permission === "granted") {
                  new Notification("Cogni-Flow Alert 🧠", {
                    body: "You are distracted too much. Please take some rest and continue later.",
                    icon: "/favicon.ico" // Optional: path to your app logo
                  });
                  lastNotificationTime.current = now;
                }
              }
            }

            return newScore;
          });

          // Fatigue Point System
          setFatigue((prev) => {
            if (currentStatus === "DISTRACTED: DROWSY") return Math.min(100, prev + 5);
            if (currentStatus === "FOCUSED") return Math.max(0, prev - 0.5); // Slowly recovers
            return Math.min(100, prev + 0.5); // Slowly ticks up over time
          });

        } catch (error) {
          console.log("Waiting for C++ Backend to start...");
          setAiStatus("CONNECTION LOST");
        }
      }, 1000); // Polls the server exactly once per second
    }

    return () => clearInterval(apiInterval);
  }, [isActive]);


  // Format time to HH:MM:SS
  const formatTime = (totalSeconds) => {
    const hours = Math.floor(totalSeconds / 3600);
    const minutes = Math.floor((totalSeconds % 3600) / 60);
    const secs = totalSeconds % 60;
    return `${hours.toString().padStart(2, '0')}:${minutes.toString().padStart(2, '0')}:${secs.toString().padStart(2, '0')}`;
  };

  const handleStart = () => {
    setIsActive(true);
    // Request permission from Windows/Mac to send notifications the first time they hit Start
    if ("Notification" in window && Notification.permission !== "granted") {
      Notification.requestPermission();
    }
  };

  const handlePause = () => setIsActive(false);
  
  const handleReset = () => {
    setIsActive(false);
    setSeconds(0);
    setMinutesSinceBreak(0);
    setConcentration(85);
    setFatigue(12);
    setAiStatus("WAITING FOR DATA...");
  };

  return (
    <div className="min-h-screen bg-black text-white p-8 font-sans">
      
      {/* Header Section */}
      <header className="mb-8 border-b border-gray-800 pb-4">
        <h1 className="text-3xl font-bold flex items-center gap-3 text-shadow-white">
          🧠 Cogni-Flow Workspace
        </h1>
        <p className="text-gray-400 mt-2 text-sm">Focus Tracking & Analysis</p>
      </header>

      {/* Main Layout Grid */}
      <div className="grid grid-cols-1 lg:grid-cols-3 gap-8">
        
        {/* LEFT COLUMN: Video Stream Bounding Box */}
        <div className="lg:col-span-2 space-y-4">
          <div className="flex items-center gap-2">
            <div className={`w-2 h-2 rounded-full ${isActive ? 'bg-emerald-500 animate-pulse' : 'bg-gray-600'}`}></div>
            <h2 className="text-xl font-semibold text-white">
              Live Neural Feed {isActive ? '' : '(Paused)'}
            </h2>
            
            {/* New UI element to show the raw status coming from C++ */}
            {isActive && (
              <span className={`ml-auto px-3 py-1 rounded-full text-xs font-bold border ${
                aiStatus === "FOCUSED" ? "bg-emerald-900/50 border-emerald-500 text-emerald-400" : 
                aiStatus === "CONNECTION LOST" ? "bg-red-900/50 border-red-500 text-red-400" :
                "bg-orange-900/50 border-orange-500 text-orange-400"
              }`}>
                {aiStatus}
              </span>
            )}
          </div>
          
          <div className="w-full aspect-video bg-gray-900 rounded-xl border border-gray-800 overflow-hidden shadow-lg relative flex items-center justify-center">
            {!isActive && <span className="text-gray-500 absolute z-0 text-sm">Click Start to begin session...</span>}
            
            <img 
              src={isActive ? "http://localhost:5431/stream" : ""} 
              alt="Live Camera Stream" 
              className={`w-full h-full object-cover relative z-10 transition-opacity duration-300 ${isActive ? 'opacity-100' : 'opacity-0'}`}
              onError={(e) => e.target.style.display = 'none'} 
              onLoad={(e) => e.target.style.display = 'block'}
            />
          </div>
        </div>

        {/* RIGHT COLUMN: Controls & Analytics */}
        <div className="lg:col-span-1 space-y-6">
          
          {/* Session Timer Card */}
          <div className="bg-gray-900 rounded-xl p-6 border border-gray-800 shadow-md">
            <h3 className="text-lg font-medium text-white mb-6">Session Timer</h3>
            
            <div className="text-center mb-8">
              <span className="text-5xl font-mono font-bold tracking-wider text-white">
                {formatTime(seconds)}
              </span>
            </div>

            <div className="flex justify-center gap-3">
              <button 
                onClick={handleStart}
                disabled={isActive}
                className="px-6 py-2 bg-blue-600 hover:bg-blue-500 disabled:opacity-50 disabled:cursor-not-allowed text-white font-medium rounded-lg transition-colors shadow-sm"
              >
                Start
              </button>
              <button 
                onClick={handlePause}
                disabled={!isActive}
                className="px-6 py-2 bg-gray-700 hover:bg-gray-600 disabled:opacity-50 disabled:cursor-not-allowed text-white font-medium rounded-lg transition-colors shadow-sm"
              >
                Pause
              </button>
              <button 
                onClick={handleReset}
                className="px-6 py-2 bg-red-600 hover:bg-red-500 text-white font-medium rounded-lg transition-colors shadow-sm"
              >
                Reset
              </button>
            </div>
          </div>

          {/* Real-Time Analytics Card */}
          <div className="bg-gray-900 rounded-xl p-6 border border-gray-800 shadow-md">
            <h3 className="text-lg font-medium text-white mb-6">Cognitive Metrics</h3>
            
            <div className="space-y-6">
              {/* Concentration Level */}
              <div>
                <div className="flex justify-between mb-2">
                  <span className="text-sm font-medium text-gray-300">Concentration Level</span>
                  <span className={`text-sm font-bold ${concentration < 30 ? 'text-red-500' : 'text-blue-500'}`}>
                    {Math.round(concentration)}%
                  </span>
                </div>
                <div className="w-full bg-gray-800 rounded-full h-2.5">
                  <div 
                    className={`h-2.5 rounded-full transition-all duration-1000 ease-out ${concentration < 30 ? 'bg-red-500' : 'bg-blue-500'}`}
                    style={{ width: `${concentration}%` }}
                  ></div>
                </div>
              </div>

              {/* Fatigue Level */}
              <div>
                <div className="flex justify-between mb-2">
                  <span className="text-sm font-medium text-gray-300">Fatigue Level</span>
                  <span className="text-sm font-bold text-orange-500">{Math.round(fatigue)}%</span>
                </div>
                <div className="w-full bg-gray-800 rounded-full h-2.5">
                  <div 
                    className={`h-2.5 rounded-full transition-all duration-1000 ease-out ${fatigue > 70 ? 'bg-red-500' : 'bg-orange-500'}`} 
                    style={{ width: `${fatigue}%` }}
                  ></div>
                </div>
              </div>

              {/* Time Since Last Break */}
              <div className="pt-4 border-t border-gray-800">
                <div className="flex justify-between items-center">
                  <span className="text-sm font-medium text-gray-300">Time Since Last Break</span>
                  <span className="text-lg font-bold text-white">{minutesSinceBreak} mins</span>
                </div>
                {minutesSinceBreak > 45 && (
                  <p className="text-xs text-orange-500 mt-1 font-medium">Break recommended soon.</p>
                )}
              </div>
            </div>
          </div>

        </div>
      </div>
    </div>
  );
};

export default Workspace;