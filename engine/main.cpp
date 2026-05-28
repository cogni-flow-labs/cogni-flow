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
#include <opencv2/face.hpp>
#include <opencv2/calib3d.hpp>
#include <opencv2/core/utils/logger.hpp>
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

    // AI Components
    cv::CascadeClassifier face_detector;
    cv::Ptr<cv::face::Facemark> landmark_detector;
    std::vector<cv::Point3f> model_points;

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

    // Initialize the AI models and standard 3D facial reference points
    bool load_ai_models() {
        std::cout << "[Info] Booting Cogni-Flow AI Engine..." << std::endl;
        if (!face_detector.load("models/haarcascade_frontalface_default.xml")) {
            std::cerr << "[Error] Could not find HaarCascade model." << std::endl;
            return false;
        }
        
        landmark_detector = cv::face::FacemarkLBF::create();
        landmark_detector->loadModel("models/lbfmodel.yaml");

        // Standard 3D facial coordinates for solvePnP pose estimation
        model_points.push_back(cv::Point3f(0.0f, 0.0f, 0.0f));               // Nose tip
        model_points.push_back(cv::Point3f(0.0f, -330.0f, -65.0f));          // Chin
        model_points.push_back(cv::Point3f(-225.0f, 170.0f, -135.0f));       // Left eye left corner
        model_points.push_back(cv::Point3f(225.0f, 170.0f, -135.0f));        // Right eye right corner
        model_points.push_back(cv::Point3f(-150.0f, -150.0f, -125.0f));      // Left Mouth corner
        model_points.push_back(cv::Point3f(150.0f, -150.0f, -125.0f));       // Right mouth corner

        std::cout << "[Info] AI Models loaded successfully." << std::endl;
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
                            if (encoded_frame.empty()) {
                                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                                continue;
                            }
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

        // Virtual camera lens parameters for 3D projection mapping
        double focal_length = frame_width;
        cv::Point2d center = cv::Point2d(frame_width / 2, frame_height / 2);
        cv::Mat camera_matrix = (cv::Mat_<double>(3, 3) << focal_length, 0, center.x, 0, focal_length, center.y, 0, 0, 1);
        cv::Mat dist_coeffs = cv::Mat::zeros(4, 1, cv::DataType<double>::type);

        int frame_count = 0;

        // Performance Optimization: Cache state to interleave heavy AI math
        cv::Rect cached_face;
        cv::Point2f cached_nose;
        std::string cached_label = "";
        cv::Scalar cached_color = cv::Scalar(0, 255, 0);
        bool cache_valid = false;

        while (is_running) {
            camera >> raw_frame;
            
            if (raw_frame.empty()) {
                std::cerr << "[Warning] Dropped frame." << std::endl;
                continue;
            }

            // Clone driver heap memory to guarantee AVX vector alignment for OpenCV math
            cv::Mat safe_frame = raw_frame.clone();
            frame_count++;

            try {
                // Throttling: Execute AI pipeline every 3rd frame (10 FPS logic, 30 FPS render)
                if (frame_count % 3 == 0) {
                    cv::Mat gray, small_gray;
                    
                    // Extract green channel for processing without color conversion
                    cv::extractChannel(safe_frame, gray, 1);
                    
                    // Proxy Resolution: Downscale by 50% to optimize Haar Cascade performance
                    cv::resize(gray, small_gray, cv::Size(), 0.5, 0.5, cv::INTER_LINEAR);

                    std::vector<cv::Rect> faces;
                    face_detector.detectMultiScale(small_gray, faces, 1.1, 4, 0, cv::Size(30, 30));

                    if (faces.size() > 0) {
                        // Isolate primary subject
                        cv::Rect largest_face = faces[0];
                        for (const auto& face : faces) {
                            if (face.area() > largest_face.area()) largest_face = face;
                        }

                        // Upscale coordinates back to high-resolution frame dimensions
                        largest_face.x *= 2;
                        largest_face.y *= 2;
                        largest_face.width *= 2;
                        largest_face.height *= 2;
                        largest_face &= cv::Rect(0, 0, safe_frame.cols, safe_frame.rows);
                        
                        if (largest_face.width >= 50 && largest_face.height >= 50) {
                            std::vector<cv::Rect> single_face = { largest_face };
                            std::vector<std::vector<cv::Point2f>> landmarks;
                            
                            // Execute precise 68-point landmark detection on unscaled frame
                            if (landmark_detector->fit(safe_frame, single_face, landmarks) && !landmarks.empty()) {
                                if (landmarks[0].size() >= 68) {
                                    
                                    // Map 2D facial landmarks to corresponding 3D model vertices
                                    std::vector<cv::Point2f> image_points = {
                                        landmarks[0][30], landmarks[0][8], landmarks[0][36],
                                        landmarks[0][45], landmarks[0][48], landmarks[0][54]
                                    };

                                    // Compute 3D rotation and translation vectors
                                    cv::Mat rotation_vector, translation_vector;
                                    cv::solvePnP(model_points, image_points, camera_matrix, dist_coeffs, rotation_vector, translation_vector);

                                    // Decompose vectors into Euler angles
                                    cv::Mat rotation_matrix;
                                    cv::Rodrigues(rotation_vector, rotation_matrix);
                                    rotation_matrix.convertTo(rotation_matrix, CV_64F);
                                    translation_vector.convertTo(translation_vector, CV_64F);

                                    cv::Mat proj_matrix = (cv::Mat_<double>(3, 4) <<
                                        rotation_matrix.at<double>(0, 0), rotation_matrix.at<double>(0, 1), rotation_matrix.at<double>(0, 2), 0,
                                        rotation_matrix.at<double>(1, 0), rotation_matrix.at<double>(1, 1), rotation_matrix.at<double>(1, 2), 0,
                                        rotation_matrix.at<double>(2, 0), rotation_matrix.at<double>(2, 1), rotation_matrix.at<double>(2, 2), 0);

                                    cv::Mat euler_angles;
                                    cv::decomposeProjectionMatrix(proj_matrix, camera_matrix, rotation_matrix, translation_vector, cv::noArray(), cv::noArray(), cv::noArray(), euler_angles);

                                    // Extract Yaw (Y-axis rotation) for distraction thresholding
                                    double yaw = euler_angles.at<double>(1, 0);

                                    // Update state cache
                                    cached_face = largest_face;
                                    cached_nose = image_points[0];
                                    if (abs(yaw) > 50.0) {
                                        cached_label = "DISTRACTED";
                                        cached_color = cv::Scalar(0, 0, 255);
                                    } else {
                                        cached_label = "FOCUSED";
                                        cached_color = cv::Scalar(0, 255, 0);
                                    }
                                    cache_valid = true;
                                }
                            }
                        }
                    } else {
                        // Clear cache
                        cache_valid = false; 
                    }
                }

                // Render latest state from cache on every frame for 30 FPS visual output
                if (cache_valid) {
                    cv::rectangle(safe_frame, cached_face, cv::Scalar(255, 0, 0), 2);
                    cv::circle(safe_frame, cached_nose, 4, cv::Scalar(0, 0, 255), -1);
                    cv::putText(safe_frame, cached_label, cv::Point(30, 50), cv::FONT_HERSHEY_DUPLEX, 1.2, cached_color, 2);
                }

            } catch (const std::exception& e) {
                std::cerr << "\n[CRITICAL ERROR] " << e.what() << std::endl;
            }

            // Compress matrix to JPEG format
            cv::imencode(".jpg", safe_frame, temp_buffer);
            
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
    // Initialize Windows Sockets for httplib web server
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed." << std::endl;
        return EXIT_FAILURE;
    }

    // Suppress verbose OpenCV plugin warnings
    cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_ERROR);
    
    // Disable hardware optimization to prevent pre-compiled DLL AVX segmentation faults
    cv::setNumThreads(1);         
    cv::setUseOptimized(false); 

    // Instantiate the server object
    MjpegServer stream_server(5431, 640, 480);
    
    // Boot AI Engine
    if (!stream_server.load_ai_models()) {
        return EXIT_FAILURE;
    }

    // Attempt camera connection
    if (!stream_server.initialize_camera(0)) {
        return EXIT_FAILURE;
    }

    // Start the server
    stream_server.start();
    
    // Cleanup Windows Sockets
    WSACleanup();
    return EXIT_SUCCESS;
}