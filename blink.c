/**
 * Copyright (c) 2020 Raspberry Pi (Trading) Ltd.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "pico/stdlib.h"
// #include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/adc.h"
// #include "single_spi.pio.h"
#include <stdio.h>

// Define the pins
#define PIN_SCK 2
#define PIN_CSN 5

// Define the 4 parallel data lanes (MOSI pins)
#define PIN_MOSI0 3 
#define PIN_MOSI1 10
#define PIN_MOSI2 15
#define PIN_MOSI3 19

#define LED_PIN PICO_DEFAULT_LED_PIN
#define DEBUG_PIN 16

// Configurable minimal timing (in microseconds). Set to 0 for fastest.
#ifndef SPI_DELAY_CS_SETUP_US
#define SPI_DELAY_CS_SETUP_US 1u
#endif
#ifndef SPI_DELAY_SETUP_US
#define SPI_DELAY_SETUP_US    1u
#endif
#ifndef SPI_DELAY_HIGH_US
#define SPI_DELAY_HIGH_US     1u
#endif
#ifndef SPI_DELAY_LOW_US
#define SPI_DELAY_LOW_US      0u
#endif

// Send four 12-bit words in parallel on MOSI0..3, MSB first, SPI Mode 0
// Shared CSN and SCK. Data is driven and made stable before the rising edge.
void bitbang_spi_12x4(uint16_t d0, uint16_t d1, uint16_t d2, uint16_t d3) {
    // Assert CSN (active low)
    gpio_put(PIN_CSN, 0);
    if (SPI_DELAY_CS_SETUP_US) sleep_us(SPI_DELAY_CS_SETUP_US);

    for (int i = 11; i >= 0; --i) {
        // Present next data bit on each lane
        gpio_put(PIN_MOSI0, (d0 >> i) & 1);
        gpio_put(PIN_MOSI1, (d1 >> i) & 1);
        gpio_put(PIN_MOSI2, (d2 >> i) & 1);
        gpio_put(PIN_MOSI3, (d3 >> i) & 1);

    // Optional data setup time before sampling edge
    if (SPI_DELAY_SETUP_US) sleep_us(SPI_DELAY_SETUP_US);

        // Rising edge: receiver samples here in Mode 0
    gpio_put(PIN_SCK, 1);
    if (SPI_DELAY_HIGH_US) sleep_us(SPI_DELAY_HIGH_US);

        // Return clock low (idle)
        gpio_put(PIN_SCK, 0);
        if (SPI_DELAY_LOW_US) sleep_us(SPI_DELAY_LOW_US);
    }

    // Deassert CSN. No trailing sleep needed for Mode 0.
    gpio_put(PIN_CSN, 1);
}

int main() {
    // Standard Pico setup
    stdio_init_all();
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);

    gpio_init(DEBUG_PIN);
    gpio_set_dir(DEBUG_PIN, GPIO_OUT);

    // Init SPI pins
    gpio_init(PIN_CSN);
    gpio_set_dir(PIN_CSN, GPIO_OUT);
    gpio_put(PIN_CSN, 1); // CSn high

    gpio_init(PIN_SCK);
    gpio_set_dir(PIN_SCK, GPIO_OUT);
    gpio_put(PIN_SCK, 0); // SCK low

    gpio_init(PIN_MOSI0);
    gpio_set_dir(PIN_MOSI0, GPIO_OUT);
    gpio_init(PIN_MOSI1);
    gpio_set_dir(PIN_MOSI1, GPIO_OUT);
    gpio_init(PIN_MOSI2);
    gpio_set_dir(PIN_MOSI2, GPIO_OUT);
    gpio_init(PIN_MOSI3);
    gpio_set_dir(PIN_MOSI3, GPIO_OUT);

    // Init ADC
    adc_init();
    adc_gpio_init(26); // ADC0
    adc_gpio_init(27); // ADC1
    // Blink the LED to show the program is running
    gpio_put(LED_PIN, 1);
    sleep_ms(500);
    gpio_put(LED_PIN, 0);
    sleep_ms(500);

    // Pulse debug pin before transaction
    gpio_put(DEBUG_PIN, 1);
    sleep_ms(1);
    gpio_put(DEBUG_PIN, 0);

    // --- Main Loop ---
    while (true) {
  

        // Read ADC values
        adc_select_input(0); // Select ADC0 (GP26)
        uint16_t adc0_raw = adc_read();
        adc_select_input(1); // Select ADC1 (GP27)
        uint16_t adc1_raw = adc_read();

        printf("ADC0 (GP26): %d, ADC1 (GP27): %d\n", adc0_raw, adc1_raw);

        // Send the 12 MSBs (raw 12-bit values) of ADC0 and ADC1 in parallel.
        // ADC is 12-bit on Pico, so mask just in case.
        bitbang_spi_12x4(adc0_raw & 0x0FFF, adc1_raw & 0x0FFF, 0xA00, 0xA00);


        /*
        // Bitbang 0xAAA (101010101010) for SPI Mode 0
        gpio_put(PIN_CSN, 0);
        sleep_us(1);

        for (int i = 11; i >= 0; i--) {
            // Set MOSI to the current bit value
            gpio_put(PIN_MOSI0, (0xAAA >> i) & 1);
            sleep_us(1);

            // Pulse clock
            gpio_put(PIN_SCK, 1);
            sleep_us(1);
            gpio_put(PIN_SCK, 0);
            sleep_us(1);
        }

        gpio_put(PIN_CSN, 1);
        sleep_us(1);
        */

        /*
        // The data for each of the 4 lanes
        uint16_t data0 = 0x000;
        uint16_t data1 = 0x000;
        uint16_t data2 = 0x000;
        uint16_t data3 = 0x000;

    // Clear GO (IRQ0) and readiness IRQ4 (last SM) before starting a new cycle
        pio_interrupt_clear(pio, 0); // GO flag
        pio_interrupt_clear(pio, 1); // Last-SM readiness (IRQ4)

        // Push the data to the respective FIFOs.
        pio_sm_put(pio, sm0, data0);
        // pio_sm_put(pio, sm1, data1);
        // pio_sm_put(pio, sm2, data2);
        // pio_sm_put(pio, sm3, data3);

    // Wait only for last SM (sm3) readiness: it asserts IRQ4 when past pull barrier
        while (!pio_interrupt_get(pio, 1));
        pio_interrupt_clear(pio, 1);

    // Now send the synchronous "Go" signal to the SM on IRQ 0.
        pio_sm_exec(pio, sm0, pio_encode_irq_set(false, 0));
        */
    }
}
