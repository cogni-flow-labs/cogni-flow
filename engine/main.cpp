// ==========================================
// MINGW COMPILER PATCH: Windows 10 API Fix
// ==========================================
// We need these specific headers because httplib web server relies on native 
// network sockets to transmit data. Without this, compiling via MinGW on Windows
// will fail to find the underlying definitions
#include <winsock2.h>
#include <ws2tcpip.h>

#ifdef __MINGW32__
// MinGW was missing some modern windows API exports. 
// This line explicitly links those missing socket functions
extern "C" void WSAAPI GetAddrInfoExCancel(LPHANDLE lpHandle);
#endif
// ==========================================

#include <atomic>
#include <deque>
#include <httplib.h>
#include <iostream>
#include <mutex>
#include <numeric>
#include <opencv2/calib3d.hpp>
#include <opencv2/core/utils/logger.hpp>
#include <opencv2/face.hpp>
#include <opencv2/opencv.hpp>
#include <string>
#include <thread>
#include <vector>

class MjpegServer {

private:
    // Core components
    httplib::Server server;
    cv::VideoCapture camera;
    
    // Concurrency: encoded_frame is written to by the camera thread and read by the web server thread.
    // frame_mutex locks this memory space so the camera doesn't overwrite 
    // the image halfway through the web server reading it.
    std::vector<uchar> encoded_frame;
    std::mutex frame_mutex;
    
    // api_focus_state serves a similar purpose to encoded_frame, but for the JSON text API.
    std::string current_focus_state = "INITIALIZING";
    std::mutex state_mutex;
    
    // std::atomic ensures that switching this boolean on/off is a safe operation 
    // across multiple CPU cores without needing a heavy mutex lock.
    std::atomic<bool> is_running;
    
    // Stream UI Configuration
    const int port;
    const int frame_width;
    const int frame_height;
    
    // Holds the active, frame-by-frame data needed to UI rendering and HTTP API delivery
    std::deque<double> gaze_buffer;
    const size_t MAX_BUFFER_SIZE = 50;     
    int frames_eyes_closed = 0;            
    std::string cached_label = "";
    cv::Scalar cached_color = cv::Scalar(0, 255, 0);

    
    const int CALIBRATION_MAX_FRAMES = 30; // ~3 seconds of data collection
    // Holds persistent mathematical baselines specific to the user sitting in front
    double resting_yaw = 0.0;
    double dynamic_ear_threshold = 0.24;     
    double dynamic_variance_threshold = 0.015; 
    bool is_calibrated = false;
    int calibration_frame_count = 0;
    double calibration_ear_sum = 0.0;
    double calibration_yaw_sum = 0.0;
    const double YAW_LIMIT = 55.0; 
    const int DROWSINESS_LIMIT = 15;       
    
    // The AI models: Haar cascades find the bounding box of the face, 
    // and the LBF model maps the 68 points inside it.
    cv::CascadeClassifier face_detector;
    cv::Ptr<cv::face::Facemark> landmark_detector;
    std::vector<cv::Point3f> model_points;

public:
    // Constructor
    MjpegServer(int port = 8080, int width = 640, int height = 480) 
        : port(port), frame_width(width), frame_height(height), is_running(false) {}

    // Destructor to ensure clean shutdown
    ~MjpegServer() {
        stop();
    }

    bool initialize_camera(int camera_id = 0) {
        // CAP_DSHOW (DirectShow) is used because standard camera initialization on Windows can take up to 10 seconds.
        // DirectShow forces an immediate, low-level hardware connection.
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

    // Pre-loads all required files into RAM before the server loop starts to avoid latency.
    bool load_ai_models() {
        std::cout << "[Info] Booting Cogni-Flow AI Engine..." << std::endl;
        if (!face_detector.load("models/haarcascade_frontalface_default.xml")) {
            std::cerr << "[Error] Could not find HaarCascade model." << std::endl;
            return false;
        }
        
        landmark_detector = cv::face::FacemarkLBF::create();
        landmark_detector->loadModel("models/lbfmodel.yaml");

        // These points represent a standard human face in 3D space (Z-axis included). 
        // We will project these against our 2D camera feed later to calculate head rotation.
        model_points = {
            cv::Point3f(0.0f, 0.0f, 0.0f),            // Nose tip
            cv::Point3f(0.0f, -330.0f, -65.0f),       // Chin
            cv::Point3f(-225.0f, 170.0f, -135.0f),    // Left eye corner
            cv::Point3f(225.0f, 170.0f, -135.0f),     // Right eye corner
            cv::Point3f(-150.0f, -150.0f, -125.0f),   // Left Mouth
            cv::Point3f(150.0f, -150.0f, -125.0f)     // Right mouth
        };

        std::cout << "[Info] AI Models loaded successfully." << std::endl;
        return true;
    }

    void start() {
        if (is_running) return;
        is_running = true;

        setup_routes();

        std::cout << "[Info] Starting MJPEG stream on http://localhost:" << port << "/stream" << std::endl;
        
        // Fire up the web server on a background thread so it doesn't block the camera processing loop.
        std::thread server_thread([this]() {
            server.listen("0.0.0.0", port);
        });

        // Auto Launching we installed as an APP -> Currently for windows only
        std::cout << "[Info] Launching Dashboard in default browser..." << std::endl;
        std::string command = "start http://localhost:" + std::to_string(port);
        system(command.c_str());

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
        // Serving the compiled react application
        server.set_mount_point("/", "./dist");
        // MJPEG is essentially a fast slideshow of JPEG images. 
        // "multipart/x-mixed-replace" tells the browser to keep the connection open and 
        // replace the old image with the new one.
        server.Get("/stream", [this](const httplib::Request& req, httplib::Response& res) {
            res.set_content_provider("multipart/x-mixed-replace; boundary=frame",
                [this](size_t offset, httplib::DataSink& sink) {
                    
                    while (is_running) {
                        std::vector<uchar> local_buffer;
                        {
                            // We lock the mutex just long enough to copy the frame into our local buffer, 
                            // freeing the camera to capture the next frame immediately.
                            std::lock_guard<std::mutex> lock(frame_mutex);
                            if (encoded_frame.empty()) {
                                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                                continue;
                            }
                            local_buffer = encoded_frame;
                        }

                        // Build HTTP headers required for image transmission
                        std::string header = "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: " 
                                             + std::to_string(local_buffer.size()) + "\r\n\r\n";
                        
                        // Push the data to the connected web browser
                        if (!sink.write(header.data(), header.size())) break;
                        if (!sink.write(reinterpret_cast<const char*>(local_buffer.data()), local_buffer.size())) break;
                        if (!sink.write("\r\n\r\n", 4)) break;

                        // Prevent the while look from consuming 100% of the CPU
                        std::this_thread::sleep_for(std::chrono::milliseconds(30));
                    }
                    return true; 
                }
            );
        });

        // A simple, lightweight endpoint that returns pure JSON data so frontend dashboards can read the active state.
        server.Get("/api/focus-state", [this](const httplib::Request& req, httplib::Response& res) {
            std::string safe_state;
            {
                std::lock_guard<std::mutex> lock(state_mutex);
                safe_state = current_focus_state;
            }

            std::string json = R"({"status": ")" + safe_state + R"("})";
            res.set_content(json, "application/json");

            // Allow external frontends (like React running on a different port) to fetch this data.
            res.set_header("Access-Control-Allow-Origin", "*"); 
        });
    }

    // The primary hardware interaction loop.
    void capture_loop() {
        cv::Mat raw_frame;
        std::vector<uchar> temp_buffer;

        // Mathematically Simulate a Virtual camera lens parameters for 3D projection mapping from 2D captured image
        double focal_length = frame_width;
        cv::Point2d center = cv::Point2d(frame_width / 2, frame_height / 2);
        cv::Mat camera_matrix = (cv::Mat_<double>(3, 3) << focal_length, 0, center.x, 0, focal_length, center.y, 0, 0, 1);
        cv::Mat dist_coeffs = cv::Mat::zeros(4, 1, cv::DataType<double>::type);

        int frame_count = 0;

        // We Cache data to skip heavy AI frames multiple times
        cv::Rect cached_face;
        cv::Point2f cached_nose;
        bool cache_valid = false;

        while (is_running) {
            camera >> raw_frame;
            
            if (raw_frame.empty()) {
                std::cerr << "[Warning] Dropped frame." << std::endl;
                continue;
            }

            // .clone() forces OpenCV to copy the frame from the hardware buffer to a fresh block of continuous RAM.
            // Failing to do this causes math operations to crash on Windows due to AVX vector alignment issues.
            cv::Mat safe_frame = raw_frame.clone();
            frame_count++;

            try {
                // Throttle AI evaluation to ~10fps to save CPU overhead, while rendering UI at full 30fps.
                if (frame_count % 3 == 0) {
                    cv::Mat gray, small_gray;
                    
                    // We need grayscale for processing. But extracting the green channel is actually way faster.
                    // The green channel generally gives almost equally precise data from the image for face detection
                    cv::extractChannel(safe_frame, gray, 1);
                    
                    // Downscale the image to improve processing speed of Haar Casscade algorigthm
                    cv::resize(gray, small_gray, cv::Size(), 0.5, 0.5, cv::INTER_LINEAR);

                    std::vector<cv::Rect> faces;
                    face_detector.detectMultiScale(small_gray, faces, 1.1, 4, 0, cv::Size(30, 30));

                    if (faces.size() > 0) {
                        cv::Rect largest_face = faces[0];
                        for (const auto& face : faces) {
                            if (face.area() > largest_face.area()) largest_face = face;
                        }

                        // Because we detected on downscaled image we need to upscale it back to get original HD frame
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

                                    // solvePnP uses our 2D camera points and maps against the 3D 'model points' to obtain
                                    // exact angle of head
                                    cv::Mat rotation_vector, translation_vector;
                                    cv::solvePnP(model_points, image_points, camera_matrix, dist_coeffs, rotation_vector, translation_vector);

                                    // Decompose vectors into Euler angles
                                    cv::Mat rotation_matrix;
                                    cv::Rodrigues(rotation_vector, rotation_matrix);
                                    rotation_matrix.convertTo(rotation_matrix, CV_64F);
                                    translation_vector.convertTo(translation_vector, CV_64F);

                                    // Build a 3x4 projection matrix representing the camera view in 3D space
                                    cv::Mat proj_matrix = (cv::Mat_<double>(3, 4) <<
                                        rotation_matrix.at<double>(0, 0), rotation_matrix.at<double>(0, 1), rotation_matrix.at<double>(0, 2), 0,
                                        rotation_matrix.at<double>(1, 0), rotation_matrix.at<double>(1, 1), rotation_matrix.at<double>(1, 2), 0,
                                        rotation_matrix.at<double>(2, 0), rotation_matrix.at<double>(2, 1), rotation_matrix.at<double>(2, 2), 0);

                                    cv::Mat euler_angles;
                                    cv::decomposeProjectionMatrix(proj_matrix, camera_matrix, rotation_matrix, translation_vector, cv::noArray(), cv::noArray(), cv::noArray(), euler_angles);

                                    // We only care about Yaw (Y-axis rotation - looking left vs right)
                                    double yaw = euler_angles.at<double>(1, 0);

                                    std::vector<cv::Point2f> left_eye_points;
                                    for (int i = 36; i <= 41; i++) left_eye_points.push_back(landmarks[0][i]);
                                    std::vector<cv::Point2f> right_eye_points;
                                    for (int i = 42; i <= 47; i++) right_eye_points.push_back(landmarks[0][i]);

                                    // Calculate Eye Aspect Ratio (EAR)
                                    double left_ear = get_ear(left_eye_points);
                                    double right_ear = get_ear(right_eye_points);
                                    double average_ear = (left_ear + right_ear) / 2.0;

                                    // Calculate Gaze Ratios using the unscaled raw frame
                                    double left_gaze_ratio = get_gaze_ratio(left_eye_points, safe_frame);
                                    double right_gaze_ratio = get_gaze_ratio(right_eye_points, safe_frame);
                                    double average_gaze = (left_gaze_ratio + right_gaze_ratio) / 2.0;

                                    // Manage Rolling Gaze Buffer
                                    gaze_buffer.push_back(average_gaze);
                                    if (gaze_buffer.size() > MAX_BUFFER_SIZE) {
                                        gaze_buffer.pop_front();
                                    }
                                    double gaze_variance = calculate_variance(gaze_buffer);

                                    // Blink / Drowsiness Tracking (Using dynamic threshold)
                                    if (average_ear < dynamic_ear_threshold) {
                                        frames_eyes_closed++;
                                    } else {
                                        frames_eyes_closed = 0;
                                    }

                                    // Update state cache
                                    cached_face = largest_face;
                                    cached_nose = landmarks[0][30]; 
                                    
                                    // ==========================================
                                    // THE FOCUS EVALUATION
                                    // ==========================================
                                    
                                    if (!is_calibrated) {
                                        // As soon as we start the second thing after AI model loads 
                                        // We need to caliberate the system to adjust to the users baseline posture and features
                                        calibration_ear_sum += average_ear;
                                        calibration_yaw_sum += yaw;
                                        calibration_frame_count++;

                                        cached_label = "CALIBRATING... PLEASE LOOK STRAIGHT";
                                        cached_color = cv::Scalar(0, 255, 255); // Yellow

                                        if (calibration_frame_count >= CALIBRATION_MAX_FRAMES) {
                                            // Calculate the user's specific baselines
                                            double user_baseline_ear = calibration_ear_sum / CALIBRATION_MAX_FRAMES;
                                            resting_yaw = calibration_yaw_sum / CALIBRATION_MAX_FRAMES;

                                            // We consider drowsiness threshold at 85% of their natural baseline to ensure 
                                            // compatability for users with naturally narrow eyes
                                            dynamic_ear_threshold = user_baseline_ear * 0.85;

                                            is_calibrated = true;
                                            std::cout << "\n[Calibration Complete]" << std::endl;
                                            std::cout << "Custom EAR Threshold: " << dynamic_ear_threshold << std::endl;
                                            std::cout << "Resting Yaw: " << resting_yaw << "\n" << std::endl;
                                        }
                                    } else {
                                        bool is_far_away = largest_face.width < 120; 

                                        // We subtract the resting_yaw so a natural off-center posture isn't penalized
                                        if (abs(yaw - resting_yaw) > YAW_LIMIT) {
                                            cached_label = "DISTRACTED: LOOKING AWAY";
                                            cached_color = cv::Scalar(0, 0, 255);
                                        } 
                                        else if (frames_eyes_closed > DROWSINESS_LIMIT) {
                                            cached_label = "DISTRACTED: DROWSY";
                                            cached_color = cv::Scalar(0, 165, 255); 
                                        } 
                                        else if (!is_far_away && (average_gaze < 0.5 || average_gaze > 2.0)) {
                                            cached_label = "DISTRACTED: READING OFF-SCREEN";
                                            cached_color = cv::Scalar(0, 0, 255);
                                        } 
                                        else if (!is_far_away && gaze_buffer.size() == MAX_BUFFER_SIZE && gaze_variance < dynamic_variance_threshold) {
                                            cached_label = "DISTRACTED: ZONING OUT";
                                            cached_color = cv::Scalar(255, 0, 255); 
                                        } 
                                        else {
                                            cached_label = "FOCUSED";
                                            cached_color = cv::Scalar(0, 255, 0);
                                        }
                                    }
                                    
                                    // Safely update the shared state for the frontend API
                                    {
                                        std::lock_guard<std::mutex> lock(state_mutex);
                                        current_focus_state = cached_label;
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

    // ============================================
    // MATH UTILITY FUNCTIONS
    // ============================================

    // Calculates the ratio of white pixels in the left vs. right half of the eye.
    // A ratio close to 1.0 means looking straight ahead; higher/lower means looking sideways.
    double get_gaze_ratio(const std::vector<cv::Point2f>& eye_points, const cv::Mat& frame) {
        // bounding rect creates a perfect rectangle around the irregular polygon of the eye landmarks
        cv::Rect eye_rect = cv::boundingRect(eye_points);
        
        // Add a small padding to ensure the whole eye is captured and none of it is clipped
        eye_rect.x = std::max(0, eye_rect.x - 2);
        eye_rect.y = std::max(0, eye_rect.y - 2);
        eye_rect.width = std::min(frame.cols - eye_rect.x, eye_rect.width + 4);
        eye_rect.height = std::min(frame.rows - eye_rect.y, eye_rect.height + 4);

        cv::Mat eye_roi = frame(eye_rect);
        if (eye_roi.empty()) return 1.0;

        cv::Mat gray_eye, thresh;
        cv::cvtColor(eye_roi, gray_eye, cv::COLOR_BGR2GRAY);
        
        // Use Otsu's binarization to dynamically find the optimal threshold for the pupil
        cv::threshold(gray_eye, thresh, 0, 255, cv::THRESH_BINARY_INV | cv::THRESH_OTSU);

        int half_width = thresh.cols / 2;
        cv::Mat left_side = thresh(cv::Rect(0, 0, half_width, thresh.rows));
        cv::Mat right_side = thresh(cv::Rect(half_width, 0, thresh.cols - half_width, thresh.rows));

        // countNonZero counts only white pixels cuz in grayscale only white is non-zero pixel
        int left_white = cv::countNonZero(left_side);
        int right_white = cv::countNonZero(right_side);

        if (left_white == 0) return 1.0; // Prevent division by zero
        return static_cast<double>(right_white) / left_white;
    }

    // Calculates the Eye Aspect Ratio (EAR) to mathematically detect blinks and drowsiness.
    // It compares the vertical height of the eye to its horizontal width.
    double get_ear(const std::vector<cv::Point2f>& eye) {
        double v1 = cv::norm(eye[1] - eye[5]);
        double v2 = cv::norm(eye[2] - eye[4]);
        
        double h = cv::norm(eye[0] - eye[3]);
        
        if (h == 0.0) return 0.0; // Prevent division by zero
        return (v1 + v2) / (2.0 * h);
    }

    // Calculates statistical variance to detect "zoning out".
    // If variance is extremely low, the user's eyes haven't moved at all (staring blankly).
    double calculate_variance(const std::deque<double>& buffer) {
        if (buffer.size() < 2) return 1.0; // Not enough data yet
        
        double sum = std::accumulate(buffer.begin(), buffer.end(), 0.0);
        double mean = sum / buffer.size();
        
        double sq_sum = 0.0;
        for (double val : buffer) {
            sq_sum += (val - mean) * (val - mean);
        }

        return sq_sum / buffer.size();
    }
};

int main() {
    // Initialize Windows Sockets for httplib web server
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed." << std::endl;
        return EXIT_FAILURE;
    }

    cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_ERROR);
    
    // Explicitly lock OpenCV to a single CPU thread and disable hardware optimization.
    // This is a crucial workaround to stop MinGW compiled DLLs from causing AVX segmentation fault crashes.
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