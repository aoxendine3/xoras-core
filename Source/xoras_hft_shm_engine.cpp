#include <iostream>
#include <string>
#include <chrono>
#include <vector>
#include <sstream>
#include <iomanip>
#include <CommonCrypto/CommonHMAC.h>
#include <cstdlib>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <thread>
#include <atomic>
#include "xoras_shm.h"

#define MAX_DEPTH 10

struct HwOrderBookLevel {
    uint32_t price_cents;
    uint32_t qty_scaled;
};

struct HwOrderBook {
    HwOrderBookLevel bids[MAX_DEPTH];
    HwOrderBookLevel asks[MAX_DEPTH];
};

inline int hls_popcount16(uint16_t x) {
    int count = 0;
    for (int i = 0; i < 16; i++) {
        count += (x >> i) & 1;
    }
    return count;
}

inline int hls_popcount8(uint8_t x) {
    int count = 0;
    for (int i = 0; i < 8; i++) {
        count += (x >> i) & 1;
    }
    return count;
}

void xoras_hft_kernel(
    const HwOrderBook& local_book, 
    uint32_t* out_signal, 
    uint32_t* out_confidence
) {
    uint32_t avg_bid_price = 0;
    uint32_t avg_ask_price = 0;
    uint32_t avg_bid_qty = 0;
    uint32_t avg_ask_qty = 0;
    
    for (int i = 0; i < 4; i++) {
        avg_bid_price += local_book.bids[i].price_cents;
        avg_ask_price += local_book.asks[i].price_cents;
        avg_bid_qty += local_book.bids[i].qty_scaled;
        avg_ask_qty += local_book.asks[i].qty_scaled;
    }
    avg_bid_price /= 4;
    avg_ask_price /= 4;
    avg_bid_qty /= 4;
    avg_ask_qty /= 4;

    uint16_t inputs = 0;
    for (int i = 0; i < 4; i++) {
        inputs |= ((local_book.bids[i].price_cents >= avg_bid_price) ? 1 : 0) << (i + 0);
        inputs |= ((local_book.bids[i].qty_scaled >= avg_bid_qty) ? 1 : 0) << (i + 4);
        inputs |= ((local_book.asks[i].price_cents <= avg_ask_price) ? 1 : 0) << (i + 8);
        inputs |= ((local_book.asks[i].qty_scaled >= avg_ask_qty) ? 1 : 0) << (i + 12);
    }

    const uint16_t w_hidden[8] = {
        0b1010101010101010,
        0b0101010101010101,
        0b1100110011001100,
        0b0011001100110011,
        0b1111000011110000,
        0b0000111100001111,
        0b1111111100000000,
        0b0000000011111111
    };
    const int thresholds[8] = { 8, 8, 8, 8, 8, 8, 8, 8 };

    uint8_t hidden_activations = 0;
    for (int h = 0; h < 8; h++) {
        uint16_t xnor_val = ~(inputs ^ w_hidden[h]);
        int pop = hls_popcount16(xnor_val);
        if (pop >= thresholds[h]) {
            hidden_activations |= (1 << h);
        }
    }

    const uint8_t w_buy =  0b11001010;
    const uint8_t w_sell = 0b00110101;

    int pop_buy = hls_popcount8(~(hidden_activations ^ w_buy));
    int pop_sell = hls_popcount8(~(hidden_activations ^ w_sell));

    if (pop_buy > pop_sell && pop_buy >= 5) {
        *out_signal = 1; // BUY
        *out_confidence = pop_buy * 12;
    } else if (pop_sell > pop_buy && pop_sell >= 5) {
        *out_signal = 2; // SELL
        *out_confidence = pop_sell * 12;
    } else {
        *out_signal = 0; // HOLD
        *out_confidence = 0;
    }
}

std::string generate_signature(const std::string& query_string, const std::string& secret_key) {
    unsigned char mac[CC_SHA256_DIGEST_LENGTH];
    CCHmac(kCCHmacAlgSHA256, 
           secret_key.c_str(), secret_key.length(), 
           query_string.c_str(), query_string.length(), 
           mac);

    std::stringstream ss;
    for(int i = 0; i < CC_SHA256_DIGEST_LENGTH; i++) {
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)mac[i];
    }
    return ss.str();
}

int main() {
    std::string secret_key;
    const char* env_secret = std::getenv("XORAS_BINANCE_SECRET");
    if (env_secret) {
        secret_key = env_secret;
    } else {
        secret_key = "DEFAULT_SIMULATION_SECRET";
    }

    const char* shm_name = "/xoras_shm_ring";
    std::cout << "[HFT-SHM] C++ Shared Memory Engine Initializing..." << std::endl;

    // Open/Create POSIX Shared Memory segment
    int fd = shm_open(shm_name, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        std::cerr << "[HFT-SHM] ERROR: shm_open failed (errno " << errno << ": " << strerror(errno) << ")" << std::endl;
        return 1;
    }

    // Verify the segment size via fstat before mapping
    struct stat shm_stat;
    if (fstat(fd, &shm_stat) < 0) {
        std::cerr << "[HFT-SHM] FATAL ERROR: fstat failed (errno " << errno << ": " << strerror(errno) << ")" << std::endl;
        close(fd);
        return 1;
    }

    // Size validation gate: segment must be at least large enough to hold ShmMemory structure.
    // Operating systems (e.g. macOS) page-align allocations to page boundaries (e.g. 16KB).
    if (shm_stat.st_size < sizeof(ShmMemory)) {
        std::cerr << "[HFT-SHM] FATAL ERROR: Shared memory segment too small. "
                  << "Expected at least " << sizeof(ShmMemory) << " bytes, but found " 
                  << shm_stat.st_size << " bytes." << std::endl;
        close(fd);
        return 1;
    }

    // Set segment size to ShmMemory size (non-fatal warning if already sized)
    if (ftruncate(fd, sizeof(ShmMemory)) < 0) {
        std::cout << "[HFT-SHM] WARNING: ftruncate failed. Proceeding with mmap..." << std::endl;
    }

    // Map segment
    void* addr = mmap(NULL, sizeof(ShmMemory), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (addr == MAP_FAILED) {
        std::cerr << "[HFT-SHM] ERROR: mmap failed" << std::endl;
        close(fd);
        return 1;
    }

    ShmMemory* shm = static_cast<ShmMemory*>(addr);
    std::cout << "[HFT-SHM] Zero-Copy POSIX Shared Memory Linked." << std::endl;
    std::cout << "[HFT-SHM] Spinning on Head updates..." << std::endl;

    uint64_t tail = shm->header.input_tail.load();

    // Main execution loop
    while (true) {
        uint64_t head = shm->header.input_head.load();
        if (tail < head) {
            auto start = std::chrono::high_resolution_clock::now();

            uint64_t slot_idx = tail % 16;
            std::string line(shm->input_slots[slot_idx].data);

            // Tokenize line by comma
            std::vector<std::string> tokens;
            std::stringstream ss(line);
            std::string token;
            while (std::getline(ss, token, ',')) {
                tokens.push_back(token);
            }

            if (tokens.size() >= 17) {
                std::string symbol = tokens[0];
                HwOrderBook book;
                memset(&book, 0, sizeof(book));

                try {
                    for (int i = 0; i < 4; i++) {
                        book.bids[i].price_cents = std::stoul(tokens[1 + i * 2]);
                        book.bids[i].qty_scaled = std::stoul(tokens[2 + i * 2]);
                    }
                    for (int i = 0; i < 4; i++) {
                        book.asks[i].price_cents = std::stoul(tokens[9 + i * 2]);
                        book.asks[i].qty_scaled = std::stoul(tokens[10 + i * 2]);
                    }

                    uint32_t signal = 0;
                    uint32_t confidence = 0;
                    xoras_hft_kernel(book, &signal, &confidence);

                    uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch()
                    ).count();
                    
                    std::string action = "HOLD";
                    if (signal == 1) action = "BUY";
                    else if (signal == 2) action = "SELL";

                    std::string query_string = "symbol=" + symbol + "&side=" + action + "&type=LIMIT&timeInForce=GTC&quantity=0.01&timestamp=" + std::to_string(timestamp);
                    std::string signature = generate_signature(query_string, secret_key);

                    auto end = std::chrono::high_resolution_clock::now();
                    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

                    // Format output message
                    std::string output_msg = "[HFT-EXECUTE] BNN Signal: " + action +
                                             " (" + std::to_string(confidence) + "%)" +
                                             " | Sym: " + symbol +
                                             " | Sig: " + signature.substr(0, 15) + "..." +
                                             " | Latency: " + std::to_string(duration.count()) + " us";

                    // Write response to output ring slot
                    std::strncpy(shm->output_slots[slot_idx].data, output_msg.c_str(), sizeof(shm->output_slots[slot_idx].data) - 1);
                    shm->output_slots[slot_idx].data[sizeof(shm->output_slots[slot_idx].data) - 1] = '\0';

                    // Update output_head so Python knows the response is written
                    shm->header.output_head.store(tail + 1);

                    // Comment out console log to prevent unbuffered pipe deadlocks
                    // std::cout << "    " << output_msg << std::endl;

                } catch (...) {
                    // Ignore parsing errors and skip safely
                }
            }

            // Acknowledge read by advancing input_tail
            tail++;
            shm->header.input_tail.store(tail);
        } else {
            // Hybrid spin/yield to balance sub-microsecond latency and CPU usage
            for (int spin = 0; spin < 500; spin++) {
                if (shm->header.input_head.load() > tail) break;
                __asm__ __volatile__("yield"); // Optimized ARM64 spin yield for M4
            }
            if (shm->header.input_head.load() == tail) {
                std::this_thread::yield();
            }
        }
    }

    munmap(addr, sizeof(ShmMemory));
    close(fd);
    return 0;
}
