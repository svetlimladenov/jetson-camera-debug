#include <jetson-utils/videoSource.h>
#include <jetson-utils/videoOutput.h>
#include <jetson-utils/cudaFont.h>
#include <signal.h>
#include <thread>
#include <atomic>
#include <vector>

std::atomic<bool> signal_received{false};
std::atomic<int> capture_count{0};
std::atomic<int> success_count{0};
std::atomic<int> fail_count{0};
std::atomic<int> timeout_count{0};

void sig_handler(int signo) {
    if (signo == SIGINT) {
        printf("Received SIGINT, exiting...\n");
        signal_received = true;
    }
}

void capture_thread(videoSource* input, int thread_id) {
    printf("Capture thread %d started\n", thread_id);
    
    while (!signal_received) {
        uchar3* image = NULL;
        int status = 0;
        
        bool result = input->Capture(&image, 1000, &status);
        capture_count++;
        
        if (result) {
            success_count++;
            // printf("Thread %d: SUCCESS (frame %p)\n", thread_id, (void*)image);
        } else {
            fail_count++;
            if (status == videoSource::TIMEOUT) {
                timeout_count++;
                printf("Thread %d: TIMEOUT\n", thread_id);
            } else {
                printf("Thread %d: FAILED (status=%d)\n", thread_id, status);
            }
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    
    printf("Capture thread %d exiting\n", thread_id);
}

int main(int argc, char** argv) {
    signal(SIGINT, sig_handler);
    
    videoSource* input = videoSource::Create(argc, argv, ARG_POSITION(0));
    if (!input) {
        printf("Failed to create video source\n");
        return 1;
    }
    
    videoOutput* output = videoOutput::Create(argc, argv, ARG_POSITION(1));
    if (!output) {
        printf("Failed to create video output\n");
        return 1;
    }
    
    cudaFont* font = cudaFont::Create();
    
    // Start capture threads (they just hammer Capture())
    const int NUM_THREADS = 1;
    std::vector<std::thread> threads;
    
    for (int i = 0; i < NUM_THREADS; i++) {
        threads.emplace_back(capture_thread, input, i);
    }
    
    // Main thread: capture + render
    while (!signal_received) {
        uchar3* image = NULL;
        int status = 0;
        
        if (!input->Capture(&image, 1000, &status)) {
            if (status == videoSource::TIMEOUT) {
                continue;
            }
            break;
        }
        
        if (font) {
            char str[256];
            sprintf(str, "Threads: %d | Captures: %d | OK: %d | Fail: %d | Timeout: %d", 
                    NUM_THREADS + 1,
                    capture_count.load(), 
                    success_count.load(), 
                    fail_count.load(),
                    timeout_count.load());
            font->OverlayText(image, input->GetWidth(), input->GetHeight(),
                             str, 5, 5, make_float4(255, 255, 255, 255),
                             make_float4(0, 0, 0, 100));
        }
        
        output->Render(image, input->GetWidth(), input->GetHeight());
        output->SetStatus("Threaded Capture Test");
        
        if (!output->IsStreaming())
            break;
    }
    
    signal_received = true;
    for (auto& t : threads) {
        t.join();
    }
    
    printf("\n=== Results ===\n");
    printf("Total captures attempted: %d\n", capture_count.load());
    printf("Successes: %d\n", success_count.load());
    printf("Failures: %d\n", fail_count.load());
    printf("Timeouts: %d\n", timeout_count.load());
    
    SAFE_DELETE(input);
    SAFE_DELETE(output);
    SAFE_DELETE(font);
    
    return 0;
}
