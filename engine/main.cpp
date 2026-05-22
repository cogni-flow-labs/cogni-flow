// ==========================================
// MINGW COMPILER PATCH: Windows 10 API Fix
// ==========================================
#include <winsock2.h>
#include <ws2tcpip.h>

#ifdef __MINGW32__
extern "C" void WSAAPI GetAddrInfoExCancel(LPHANDLE lpHandle);
#endif
// ==========================================

#include <httplib.h>
#include <opencv2/opencv.hpp>
#include <iostream>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>
#include <string>

class MjpegServer {
private:
    // Core components
    httplib::Server server;
    cv::VideoCapture camera;
    
    // Thread-shared resources
    std::vector<uchar> encoded_frame;
    std::mutex frame_mutex;
    
    // Atomic flag for thread-safe state management
    std::atomic<bool> is_running;
    
    // Configuration
    const int port;
    const int frame_width;
    const int frame_height;

public:
    // Constructor with default parameters
    MjpegServer(int port = 8080, int width = 640, int height = 480) 
        : port(port), frame_width(width), frame_height(height), is_running(false) {}

    // Destructor to ensure clean shutdown
    ~MjpegServer() {
        stop();
    }

    bool initialize_camera(int camera_id = 0) {
        // CAP_DSHOW ensures fast initialization on Windows
        camera.open(camera_id, cv::CAP_DSHOW);
        
        if (!camera.isOpened()) {
            std::cerr << "[Error] Failed to initialize camera sensor." << std::endl;
            return false;
        }

        camera.set(cv::CAP_PROP_FRAME_WIDTH, frame_width);
        camera.set(cv::CAP_PROP_FRAME_HEIGHT, frame_height);
        
        std::cout << "[Info] Camera initialized at " << frame_width << "x" << frame_height << std::endl;
        return true;
    }

    void start() {
        if (is_running) return;
        is_running = true;

        setup_routes();

        std::cout << "[Info] Starting MJPEG stream on http://localhost:" << port << "/stream" << std::endl;
        
        // Launch web server in a background thread
        std::thread server_thread([this]() {
            server.listen("0.0.0.0", port);
        });

        // Run the camera capture loop in the main thread
        capture_loop();

        // Cleanup & Exit
        server.stop();
        if (server_thread.joinable()) {
            server_thread.join();
        }
    }

    void stop() {
        is_running = false;
    }

private:
    void setup_routes() {
        // [this] capture clause allows the lambda to access class members
        server.Get("/stream", [this](const httplib::Request& req, httplib::Response& res) {
            res.set_content_provider("multipart/x-mixed-replace; boundary=frame",
                [this](size_t offset, httplib::DataSink& sink) {
                    
                    while (is_running) {
                        std::vector<uchar> local_buffer;
                        
                        // 1. Safely copy the latest frame
                        {
                            std::lock_guard<std::mutex> lock(frame_mutex);
                            if (encoded_frame.empty()) continue;
                            local_buffer = encoded_frame;
                        }

                        // 2. Build HTTP headers
                        std::string header = "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: " 
                                             + std::to_string(local_buffer.size()) + "\r\n\r\n";
                        
                        // 3. Transmit data (break if browser disconnects)
                        if (!sink.write(header.data(), header.size())) break;
                        if (!sink.write(reinterpret_cast<const char*>(local_buffer.data()), local_buffer.size())) break;
                        if (!sink.write("\r\n\r\n", 4)) break;

                        // 4. Throttle to prevent CPU spikes
                        std::this_thread::sleep_for(std::chrono::milliseconds(30));
                    }
                    return true; 
                }
            );
        });
    }

    void capture_loop() {
        cv::Mat raw_frame;
        std::vector<uchar> temp_buffer;

        while (is_running) {
            camera >> raw_frame;
            
            if (raw_frame.empty()) {
                std::cerr << "[Warning] Dropped frame." << std::endl;
                continue;
            }

            // Compress matrix to JPEG format
            cv::imencode(".jpg", raw_frame, temp_buffer);
            
            // New Buffer swap in shared resource
            {
                std::lock_guard<std::mutex> lock(frame_mutex);
                encoded_frame = temp_buffer;
            }
        }
        
        // Release hardware resources
        camera.release();
    }
};

int main() {
    // Instantiate the server object
    MjpegServer stream_server(8080, 640, 480);
    
    // Attempt camera connection
    if (!stream_server.initialize_camera(0)) {
        return EXIT_FAILURE;
    }

    // Start the server
    stream_server.start();
    
    return EXIT_SUCCESS;
}