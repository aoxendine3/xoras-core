#include <iostream>
#include <string>
#include <chrono>
#include <vector>
#include <sstream>
#include <iomanip>
#include <CommonCrypto/CommonHMAC.h>
#include <cstdlib>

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
    // 1. Calculate baselines for normalization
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

    // 2. Map continuous order book telemetry to 16-bit binary activations
    uint16_t inputs = 0;
    for (int i = 0; i < 4; i++) {
        // Bids Price Trend (Bits 0-3)
        inputs |= ((local_book.bids[i].price_cents >= avg_bid_price) ? 1 : 0) << (i + 0);
        // Bids Volume Trend (Bits 4-7)
        inputs |= ((local_book.bids[i].qty_scaled >= avg_bid_qty) ? 1 : 0) << (i + 4);
        // Asks Price Trend (Bits 8-11)
        inputs |= ((local_book.asks[i].price_cents <= avg_ask_price) ? 1 : 0) << (i + 8);
        // Asks Volume Trend (Bits 12-15)
        inputs |= ((local_book.asks[i].qty_scaled >= avg_ask_qty) ? 1 : 0) << (i + 12);
    }

    // 3. Hidden Layer: 8 neurons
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

    // 4. Output Layer: 1-bit dot products for BUY and SELL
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

    std::cout << "[HFT-CORE] C++ Bare Metal Execution Engine Online (BNN Enabled)." << std::endl;
    std::cout << "[HFT-CORE] Ready for live order book telemetry stream." << std::endl;

    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;

        auto start = std::chrono::high_resolution_clock::now();

        // Tokenize line by comma
        std::vector<std::string> tokens;
        std::stringstream ss(line);
        std::string token;
        while (std::getline(ss, token, ',')) {
            tokens.push_back(token);
        }

        if (tokens.size() < 17) continue;

        std::string symbol = tokens[0];
        HwOrderBook book;
        memset(&book, 0, sizeof(book));

        try {
            // Parse bids (prices & volumes)
            for (int i = 0; i < 4; i++) {
                book.bids[i].price_cents = std::stoul(tokens[1 + i * 2]);
                book.bids[i].qty_scaled = std::stoul(tokens[2 + i * 2]);
            }
            // Parse asks
            for (int i = 0; i < 4; i++) {
                book.asks[i].price_cents = std::stoul(tokens[9 + i * 2]);
                book.asks[i].qty_scaled = std::stoul(tokens[10 + i * 2]);
            }
        } catch (...) {
            continue; // Skip malformed inputs safely
        }

        // Run Binary Neural Network Kernel
        uint32_t signal = 0;
        uint32_t confidence = 0;
        xoras_hft_kernel(book, &signal, &confidence);

        // Standard HFT signing for safety tracking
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

        std::cout << "[HFT-EXECUTE] BNN Signal: " << action 
                  << " (" << confidence << "%)"
                  << " | Sym: " << symbol
                  << " | Sig: " << signature.substr(0, 15) << "..."
                  << " | Latency: " << duration.count() << " us" << std::endl;
    }

    return 0;
}
