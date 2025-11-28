#include <jetson-utils/videoSource.h>
#include <jetson-utils/videoOutput.h>
#include <jetson-utils/cudaFont.h>
#include <signal.h>
#include <chrono>
#include <atomic>
#include <thread>

std::atomic<bool> signal_received{false};
int capture_count = 0;
int success_count = 0;
int fail_count = 0;
int bug_reproduced_count = 0;

void sig_handler(int signo) {
    if (signo == SIGINT) {
        printf("Received SIGINT, exiting...\n");
        signal_received = true;
    }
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
    
    while (!signal_received) {
        uchar3* image = NULL;
        int status = 0;
        
        // First capture - consumes the frame, sets mReadOnce = true
        bool result1 = input->Capture(&image, 1000, &status);
        capture_count++;
        if (result1) {
            success_count++;
        } else {
            fail_count++;
            printf("First capture FAILED (status=%d)\n", status);
        }
        
        // IMMEDIATELY call Capture again - no new onBuffer yet
        // This should hit the mReadOnce guard and return NULL
        uchar3* image2 = NULL;
        int status2 = 0;
        bool result2 = input->Capture(&image2, 3000, &status2);  // short timeout
        capture_count++;
        if (result2) {
            success_count++;
        } else {
            fail_count++;
            bug_reproduced_count++;
            printf("Second capture FAILED (status=%d) - BUG REPRODUCED! (count=%d)\n", 
                   status2, bug_reproduced_count);
        }
        
        // Render if we got a frame
        if (image) {
            if (font) {
                char str[256];
                sprintf(str, "Captures: %d | OK: %d | Fail: %d | Bug: %d", 
                        capture_count, success_count, fail_count, bug_reproduced_count);
                font->OverlayText(image, input->GetWidth(), input->GetHeight(),
                                 str, 5, 5, make_float4(255, 255, 255, 255),
                                 make_float4(0, 0, 0, 100));
            }
            
            output->Render(image, input->GetWidth(), input->GetHeight());
            output->SetStatus("mReadOnce Bug Reproduction Test");
        }
        
        if (!output->IsStreaming())
            break;
        
        // Wait ~30ms before next iteration
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    
    printf("\n=== Results ===\n");
    printf("Total captures: %d\n", capture_count);
    printf("Successes: %d\n", success_count);
    printf("Failures: %d\n", fail_count);
    printf("Bug reproduced: %d times\n", bug_reproduced_count);
    
    SAFE_DELETE(input);
    SAFE_DELETE(output);
    SAFE_DELETE(font);
    
    return 0;
}
