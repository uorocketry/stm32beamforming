#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/spi.h>
#include <include/PhaseShifter.h>
#include <include/Vga.h>
#include <stdint.h>
#include <libopencm3/stm32/timer.h>
#include <stdbool.h>
#include <include/ProcessHostCmds.h>
#include <include/beamformerCan.h>




int main(void)
{
    rcc_clock_setup_in_hsi_out_48mhz(); 
    pe448spisetup(); //phase shifter spi setup connected to this device
    f0480spisetup();//vga spi setup
                                    
    spi_enable(SPI2);
    spi_enable(SPI1);

    // No UART on RX4: the RX1 RS485 pins (PB6, PB7, PC11, PC12) are STBY,
    // unconnected and power setpoints on this board. Do NOT call init_uart_rx();
    // it would hand PB6 (STBY) to USART1, which idles HIGH and puts the VGAs in standby.

    canSetUpClocks(); 
    canSetUpAcceptanceFilters(CAN_FILTER_MCU1_MASK); //if this is self 
    
    // Bring-up test mode: resend fixed PS/VGA values every ~100 ms so they can be
    // measured, until the first real CAN message arrives. After that, normal operation.
    volatile uint8_t test_mode = 1;
    char extractedCmdLine[DMA_MAX_RX_CMD_LENGTH] = {0};
    processedHostCmd_t processedHostCmd = {0}; //initialize to zero
    if (test_mode == 1)
    {
        setupUART(); //setup uart dma receive for host commands
    }


    while (1)
    {
        // Can message received and passed acceptance filters
        if (can_data_pending) {
            can_data_pending = false; //clear
            test_mode = 3; //exit test mode, normal operation';
            process_host_cmd_can(can_data_rx, can_id_rx);
        } else if (test_mode == 0){
            checkForUARTCommand(); //check for uart command, if received, process it
            // Fake combined CAN message: bytes 0-3 = PS1-PS4 states (0-255)
            uint8_t PS1 = 0, PS2 = 64, PS3 = 128, PS4 = 192;
            // bytes 4-7 = VGA1-VGA4 bytes (dB * 4, max 92 = 23 dB).
            uint8_t VGA1 = 0, VGA2 = 40, VGA3 = 80, VGA4 = 92;
            // Different value per chip so each one can be told apart when measuring.
            uint8_t test_data[8] = {PS1, PS2, PS3, PS4, VGA1, VGA2, VGA3, VGA4};
            process_host_cmd_can(test_data, CAN_CMD_COMBINED);

            for (volatile uint32_t i = 0; i < 1000000; i++); // roughly 100 ms at 48 MHz, not exact
        }

        else if (test_mode == 1){
            checkAndProcessForUARTCommand(extractedCmdLine); //check for uart command, if received, process it
        }
        

    }
    
    while(1);
    
    return 0;
}