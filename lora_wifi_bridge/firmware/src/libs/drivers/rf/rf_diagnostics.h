/**
 * @file rf_diagnostics.h
 * @brief RF diagnostics and health monitoring
 *
 * Provides statistics collection, health monitoring, and diagnostics
 * for RF transceivers.
 */

#ifndef RF_DIAGNOSTICS_H
#define RF_DIAGNOSTICS_H

#include <stdint.h>
#include <string.h>
#include "rf_types.h"

//==============================================================================
// Statistics Structure
//==============================================================================

typedef struct {
    // Transmission statistics
    uint32_t tx_packets_sent;        // Total packets transmitted
    uint32_t tx_packets_failed;      // Failed transmissions (timeout/error)
    uint32_t tx_bytes_sent;          // Total bytes transmitted
    uint32_t tx_retries;             // Total retry attempts

    // Reception statistics
    uint32_t rx_packets_received;    // Total valid packets received
    uint32_t rx_packets_crc_error;   // CRC errors
    uint32_t rx_bytes_received;      // Total bytes received
    uint32_t rx_packets_dropped;     // Dropped (buffer full, filtering)

    // Error statistics
    uint32_t errors_timeout;         // Timeout errors
    uint32_t errors_hw_failure;      // Hardware failures (SPI errors)
    uint32_t errors_fifo_overflow;   // FIFO overflows

    // Signal quality
    int16_t last_rssi;               // Last RSSI measurement (dBm)
    int8_t last_snr;                 // Last SNR measurement (dB)
    int16_t avg_rssi;                // Running average RSSI
    int8_t avg_snr;                  // Running average SNR
    int16_t min_rssi;                // Minimum RSSI seen
    int16_t max_rssi;                // Maximum RSSI seen

    // Timing statistics
    uint32_t total_tx_time_ms;       // Total time spent in TX
    uint32_t total_rx_time_ms;       // Total time spent in RX
    uint32_t avg_tx_duration_ms;     // Average TX duration
    uint32_t avg_rx_duration_ms;     // Average RX duration

    // Channel Activity Detection (LoRa only)
    uint32_t cad_detections;         // Times CAD detected busy channel
    uint32_t cad_clears;             // Times CAD detected clear channel

    // Uptime
    uint32_t uptime_ms;              // Time since init
    uint32_t last_reset_timestamp;   // Last statistics reset
} RfDiagnostics;

//==============================================================================
// Health Status
//==============================================================================

typedef enum {
    RF_HEALTH_UNKNOWN    = 0,  // Not yet determined
    RF_HEALTH_EXCELLENT  = 1,  // >95% success rate, good RSSI
    RF_HEALTH_GOOD       = 2,  // 80-95% success rate
    RF_HEALTH_FAIR       = 3,  // 60-80% success rate
    RF_HEALTH_POOR       = 4,  // 40-60% success rate
    RF_HEALTH_CRITICAL   = 5   // <40% success rate or HW errors
} RfHealthStatus;

//==============================================================================
// Helper Functions (inline)
//==============================================================================

static inline void rf_diagnostics_init(RfDiagnostics* diag) {
    memset(diag, 0, sizeof(RfDiagnostics));
    diag->min_rssi = 0;
    diag->max_rssi = -200;
}

static inline void rf_diagnostics_update_rssi(RfDiagnostics* diag, int16_t rssi) {
    diag->last_rssi = rssi;
    if (rssi < diag->min_rssi) diag->min_rssi = rssi;
    if (rssi > diag->max_rssi) diag->max_rssi = rssi;

    // Running average (simple exponential moving average)
    diag->avg_rssi = (diag->avg_rssi * 7 + rssi) / 8;
}

static inline void rf_diagnostics_update_snr(RfDiagnostics* diag, int8_t snr) {
    diag->last_snr = snr;
    diag->avg_snr = (diag->avg_snr * 7 + snr) / 8;
}

static inline uint8_t rf_diagnostics_calculate_link_quality(const RfDiagnostics* diag) {
    if (diag->tx_packets_sent == 0) return 0;

    uint32_t success = diag->tx_packets_sent - diag->tx_packets_failed;
    return (uint8_t)((success * 100) / diag->tx_packets_sent);
}

static inline RfHealthStatus rf_diagnostics_get_health(const RfDiagnostics* diag) {
    uint8_t link_quality = rf_diagnostics_calculate_link_quality(diag);

    if (diag->errors_hw_failure > 0) return RF_HEALTH_CRITICAL;
    if (link_quality >= 95) return RF_HEALTH_EXCELLENT;
    if (link_quality >= 80) return RF_HEALTH_GOOD;
    if (link_quality >= 60) return RF_HEALTH_FAIR;
    if (link_quality >= 40) return RF_HEALTH_POOR;
    return RF_HEALTH_CRITICAL;
}

#endif // RF_DIAGNOSTICS_H
