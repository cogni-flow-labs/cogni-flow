import React, { useState, useEffect } from 'react';

const Workspace = () => {
  // --- TIMER STATE & LOGIC ---
  const [seconds, setSeconds] = useState(0);
  const [isActive, setIsActive] = useState(false);

  // --- MOCK ANALYTICS STATE ---
  const [concentration, setConcentration] = useState(85);
  const [fatigue, setFatigue] = useState(12);
  const [minutesSinceBreak, setMinutesSinceBreak] = useState(42);

  // Timer Hook
  useEffect(() => {
    let interval = null;
    if (isActive) {
      interval = setInterval(() => {
        setSeconds((seconds) => seconds + 1);
      }, 1000);
    } else if (!isActive && seconds !== 0) {
      clearInterval(interval);
    }
    return () => clearInterval(interval);
  }, [isActive, seconds]);

  // Mock Live Data Jitter Hook (Only runs when timer is active)
  useEffect(() => {
    let aiInterval = null;
    if (isActive) {
      aiInterval = setInterval(() => {
        // Randomly shift concentration by -3 to +3
        setConcentration(prev => Math.min(100, Math.max(0, prev + (Math.floor(Math.random() * 7) - 3))));
        // Randomly shift fatigue by -1 to +2 (slowly trending up)
        setFatigue(prev => Math.min(100, Math.max(0, prev + (Math.floor(Math.random() * 4) - 1))));
      }, 2500); // Updates every 2.5 seconds
    }
    return () => clearInterval(aiInterval);
  }, [isActive]);

  // Format time to HH:MM:SS
  const formatTime = (totalSeconds) => {
    const hours = Math.floor(totalSeconds / 3600);
    const minutes = Math.floor((totalSeconds % 3600) / 60);
    const secs = totalSeconds % 60;
    return `${hours.toString().padStart(2, '0')}:${minutes.toString().padStart(2, '0')}:${secs.toString().padStart(2, '0')}`;
  };

  const handleStart = () => setIsActive(true);
  const handlePause = () => setIsActive(false);
  const handleReset = () => {
    setIsActive(false);
    setSeconds(0);
    // Reset mock data back to baseline
    setConcentration(85);
    setFatigue(12);
  };

  return (
    <div className="min-h-screen bg-black text-white p-8 font-sans">
      
      {/* Header Section */}
      <header className="mb-8 border-b border-gray-200 pb-4">
        <h1 className="text-3xl font-bold flex items-center gap-3 text-shadow-white">
          🧠 Cogni-Flow Workspace
        </h1>
        <p className="text-white mt-2 text-sm">Focus Tracking & Analysis</p>
      </header>

      {/* Main Layout Grid */}
      <div className="grid grid-cols-1 lg:grid-cols-3 gap-8">
        
        {/* LEFT COLUMN: Video Stream Bounding Box */}
        <div className="lg:col-span-2 space-y-4">
          <div className="flex items-center gap-2">
            <div className={`w-2 h-2 rounded-full ${isActive ? 'bg-emerald-500 animate-pulse' : 'bg-white'}`}></div>
            <h2 className="text-xl font-semibold text-white">
              Live Neural Feed {isActive ? '(Analyzing...)' : '(Paused)'}
            </h2>
          </div>
          
          {/* THE PLACEHOLDER: Ensure port matches your C++ engine (e.g., 5431) */}
          <div className="w-full aspect-video bg-black rounded-xl border border-gray-200 overflow-hidden shadow-lg relative flex items-center justify-center">
            <span className="text-gray-400 absolute z-0 text-sm">Waiting for C++ Engine...</span>
            <img 
              src="http://localhost:5431/stream" 
              alt="Live Camera Stream" 
              className="w-full h-full object-cover relative z-10"
              onError={(e) => e.target.style.display = 'none'} 
              onLoad={(e) => e.target.style.display = 'block'}
            />
          </div>
        </div>

        {/* RIGHT COLUMN: Controls & Analytics */}
        <div className="lg:col-span-1 space-y-6">
          
          {/* Session Timer Card */}
          <div className="bg-black rounded-xl p-6 border border-gray-200 shadow-md">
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
                className="px-6 py-2 bg-gray-200 hover:bg-gray-300 disabled:opacity-50 disabled:cursor-not-allowed text-gray-800 font-medium rounded-lg transition-colors shadow-sm"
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
          <div className="bg-black rounded-xl p-6 border border-gray-200 shadow-md">
            <h3 className="text-lg font-medium text-white mb-6">Cognitive Metrics</h3>
            
            <div className="space-y-6">
              {/* Concentration Level */}
              <div>
                <div className="flex justify-between mb-2">
                  <span className="text-sm font-medium text-white">Concentration Level</span>
                  <span className="text-sm font-bold text-blue-600">{concentration}%</span>
                </div>
                <div className="w-full bg-gray-200 rounded-full h-2.5">
                  <div 
                    className="bg-blue-500 h-2.5 rounded-full transition-all duration-500 ease-out" 
                    style={{ width: `${concentration}%` }}
                  ></div>
                </div>
              </div>

              {/* Fatigue Level */}
              <div>
                <div className="flex justify-between mb-2">
                  <span className="text-sm font-medium text-white">Fatigue Level</span>
                  <span className="text-sm font-bold text-orange-500">{fatigue}%</span>
                </div>
                <div className="w-full bg-gray-200 rounded-full h-2.5">
                  <div 
                    className={`h-2.5 rounded-full transition-all duration-500 ease-out ${fatigue > 50 ? 'bg-red-500' : 'bg-orange-400'}`} 
                    style={{ width: `${fatigue}%` }}
                  ></div>
                </div>
              </div>

              {/* Time Since Last Break */}
              <div className="pt-4 border-t border-gray-200">
                <div className="flex justify-between items-center">
                  <span className="text-sm font-medium text-white">Time Since Last Break</span>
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