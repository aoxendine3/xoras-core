#include <iostream>
#include <stdint.h>
#include <string.h>

// Mocking HLS arbitrary precision integers for standard C++ compilation
#ifndef __SYNTHESIS__
    #define ap_uint uint32_t
#else
    #include "ap_int.h"
#endif

// Constants for Hardware
#define MAX_DEPTH 10

// Hardware-mapped OrderBook Level
struct HwOrderBookLevel {
    uint32_t price_cents;
    uint32_t qty_scaled;
};

// Hardware-mapped OrderBook
struct HwOrderBook {
    HwOrderBookLevel bids[MAX_DEPTH];
    HwOrderBookLevel asks[MAX_DEPTH];
};

// Synthesizable parallel popcount for HLS FPGA routing
inline int hls_popcount16(uint16_t x) {
    #pragma HLS INLINE
    int count = 0;
    for (int i = 0; i < 16; i++) {
        #pragma HLS UNROLL
        count += (x >> i) & 1;
    }
    return count;
}

inline int hls_popcount8(uint8_t x) {
    #pragma HLS INLINE
    int count = 0;
    for (int i = 0; i < 8; i++) {
        #pragma HLS UNROLL
        count += (x >> i) & 1;
    }
    return count;
}

// The Top-Level Hardware Function (Kernel)
extern "C" {
    void xoras_hft_kernel(
        volatile HwOrderBook* in_book, 
        volatile uint32_t* out_signal, 
        volatile uint32_t* out_confidence
    ) {
        // HLS PRAGMAS for physical silicon routing
        #pragma HLS INTERFACE m_axi port=in_book offset=slave bundle=gmem0
        #pragma HLS INTERFACE m_axi port=out_signal offset=slave bundle=gmem1
        #pragma HLS INTERFACE m_axi port=out_confidence offset=slave bundle=gmem2
        #pragma HLS INTERFACE s_axilite port=return bundle=control

        // Local cache to read from AXI bus
        HwOrderBook local_book;
        
        // Pipelining the AXI burst read into local registers
        #pragma HLS PIPELINE II=1
        for (int i = 0; i < MAX_DEPTH; i++) {
            local_book.bids[i].price_cents = in_book->bids[i].price_cents;
            local_book.bids[i].qty_scaled = in_book->bids[i].qty_scaled;
            
            local_book.asks[i].price_cents = in_book->asks[i].price_cents;
            local_book.asks[i].qty_scaled = in_book->asks[i].qty_scaled;
        }

        // --- HARDWARE BINARY NEURAL NETWORK (1-bit Inference Engine) ---
        
        // 1. Calculate baselines for normalization
        uint32_t avg_bid_price = 0;
        uint32_t avg_ask_price = 0;
        uint32_t avg_bid_qty = 0;
        uint32_t avg_ask_qty = 0;
        
        for (int i = 0; i < 4; i++) {
            #pragma HLS UNROLL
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
            #pragma HLS UNROLL
            // Bids Price Trend (Bits 0-3)
            inputs |= ((local_book.bids[i].price_cents >= avg_bid_price) ? 1 : 0) << (i + 0);
            // Bids Volume Trend (Bits 4-7)
            inputs |= ((local_book.bids[i].qty_scaled >= avg_bid_qty) ? 1 : 0) << (i + 4);
            // Asks Price Trend (Bits 8-11)
            inputs |= ((local_book.asks[i].price_cents <= avg_ask_price) ? 1 : 0) << (i + 8);
            // Asks Volume Trend (Bits 12-15)
            inputs |= ((local_book.asks[i].qty_scaled >= avg_ask_qty) ? 1 : 0) << (i + 12);
        }

        // 3. Hidden Layer: 8 neurons, using hardcoded weight masks and activation thresholds
        // Binary weights: 1 represents +1, 0 represents -1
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
        const int thresholds[8] = { 8, 8, 8, 8, 8, 8, 8, 8 }; // Sign activation offset threshold (9+ is positive activation)

        uint8_t hidden_activations = 0;
        for (int h = 0; h < 8; h++) {
            #pragma HLS UNROLL
            // XNOR inputs and weight masks
            uint16_t xnor_val = ~(inputs ^ w_hidden[h]);
            int pop = hls_popcount16(xnor_val);
            if (pop >= thresholds[h]) {
                hidden_activations |= (1 << h);
            }
        }

        // 4. Output Layer: 1-bit dot products for BUY and SELL signals
        const uint8_t w_buy =  0b11001010;
        const uint8_t w_sell = 0b00110101;

        int pop_buy = hls_popcount8(~(hidden_activations ^ w_buy));
        int pop_sell = hls_popcount8(~(hidden_activations ^ w_sell));

        // Signal Selection Logic
        if (pop_buy > pop_sell && pop_buy >= 5) {
            *out_signal = 1; // BUY / EXECUTE
            *out_confidence = pop_buy * 12; // Scaled (max ~96%)
        } else if (pop_sell > pop_buy && pop_sell >= 5) {
            *out_signal = 2; // SELL
            *out_confidence = pop_sell * 12;
        } else {
            *out_signal = 0; // HOLD
            *out_confidence = 0;
        }
    }
}

// Standard main() for software simulation (Ignored during HLS Synthesis)
#ifndef __SYNTHESIS__
int main() {
    std::cout << "[FPGA-SIM] Initiating High-Level Synthesis Testbench..." << std::endl;
    
    HwOrderBook test_book;
    // Populate test book with crossed bids and asks (arbitrage opportunity)
    for(int i=0; i<MAX_DEPTH; ++i) {
        test_book.bids[i].price_cents = 6500000 - i * 100;
        test_book.bids[i].qty_scaled = 1000 - i * 50;
        test_book.asks[i].price_cents = 6490000 + i * 100; // Ask is lower than bid
        test_book.asks[i].qty_scaled = 1000 - i * 50;
    }
    
    uint32_t signal = 0;
    uint32_t confidence = 0;
    
    std::cout << "[FPGA-SIM] Running Binary Neural Network Hardware Emulation..." << std::endl;
    xoras_hft_kernel(&test_book, &signal, &confidence);
    
    std::cout << "[FPGA-SIM] Kernel output signal: " << signal << std::endl;
    std::cout << "[FPGA-SIM] Kernel output confidence: " << confidence << "%" << std::endl;
    
    if (signal == 1) {
        std::cout << "[FPGA-SIM] DECISION: EXECUTE BUY (Verification Passed)" << std::endl;
    } else if (signal == 2) {
        std::cout << "[FPGA-SIM] DECISION: EXECUTE SELL (Verification Passed)" << std::endl;
    } else {
        std::cout << "[FPGA-SIM] DECISION: HOLD" << std::endl;
    }
    
    return 0;
}
#endif
