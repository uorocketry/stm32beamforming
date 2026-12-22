#include <include/ProcessHostCmds.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <include/Vga.h>
#include <include/PhaseShifter.h>
#include <include/HostUart.h>
#include <include/beamformerCan.h>
#include <uart.h>


/*
Main function for processing uart host commands.
//need to change the implementation to match the following format:

Expecting command format: "[Attribute1ID]:[Attribute1Val1],[Attribute1Val2]...:[Attribute2ID].[Attribute2Value1],[Attribute2Value2...],[AttributeNID]:[AttributeNValue1].[AttributeNValue2...]\n"

Steps:
recieve host command into uart_rx_process_buf,
extract UART str from the buffer
parse the string according to the command ID (attribute = "ID") value (0-2)
Command ID 0: phase shift command,
Command ID 1: VGA command,
Command ID 2: Combined Command (vga and ps)


populate the processedHostCmd struct with the parsed values
send the command to the appropriate peripheral (VGA or Phase Shifter) via SPI


Command ID 0: phase shift command, expects requested phase state for all four phase shifters, in order (PS1 first, PS2... etc)
Example Format: ID.0:PS_STATES.1,6,7,8 //PS_STATES map to phaseState_e enum indexes.
- Attribute 1 : Command ID (0-2)
- Attribute 2 : Requested Phase State Enum Indexes for PS1-PS4 (state
-- Value 1: Rquested Phase State Enum Index for PS1 (stateWordTableIndex)
-- Value 2: Requested Phase State Enum Index for PS2 (stateWordTableIndex)
-- Value 3: Requested Phase State Enum Index for PS3 (stateWordTableIndex)
-- Value 4: Requested Phase State Enum Index for PS4 (stateWordTableIndex)

Command ID 1: VGA command, expects only attenuation level attribute (8 bit word, maps to one of SupportedAttenuationCommand_e)
Example Format: ID.1:ATT.1 //ATT maps to SupportedAttenuationCommand_e indexes
- Attribute 1  : Command ID (0-2)
- Attribute 2 : Vga attenuation level (0-23)

Command ID 2: Combined Command:
Example Format: ID.2:PS_IDX.1,6,7,8:ATT.1 //PS_IDXs map to phaseState_e enum indexes, VGA_ATT maps to SupportedAttenuationCommand_e indexes
- Attribute 1 : Command ID (0-2)
- Attribute 2 : Requested Phase State Enum Indexes for PS1-PS4 (stateWordTableIndex)
-- Value 1: Rquested Phase State Enum Index for PS1 (stateWordTableIndex)
-- Value 2: Requested Phase State Enum Index for PS2 (stateWordTableIndex)
-- Value 3: Requested Phase State Enum Index for PS3 (stateWordTableIndex)
-- Value 4: Requested Phase State Enum Index for PS4 (stateWordTableIndex)
-Attribute 3 : VGA attenuation level (0-23)

*/

// Parses one UART command line and sends it to the chips.
// static: only called by process_host_cmd_uart in this file.
/*
static host_cmd_rc_e processExtractedCmdStr_Uart(char *extractedCmdLine,
                                          processedHostCmd_t *processedHostCmd)
{
    uint8_t parsedCommandId = 0u;
    memset(processedHostCmd, 0, sizeof(*processedHostCmd)); // first clear any remenants from a previous command

    if (sscanf(extractedCmdLine, "ID.%hhu", &parsedCommandId) != 1)
    { // next, determine command type
        return INVALID_COMMAND_ID;
    }
    processedHostCmd->CommandId = (hostCmdId_e)parsedCommandId;

    switch (processedHostCmd->CommandId)
    {
    case HOST_CMD_VGA:
    {
        //VGA command expected format: ID.0:ATT.23
        //attenuation passed by host as a character, but we want it as an integer. extract the char, interpret as int type, and then switch to supported attenuation cmd
        //only the supported values can be processed
        
        uint8_t commandID = 0u;
        uint8_t targetAttIdx[4] = {0};
        if (sscanf(extractedCmdLine, "ID.%hhu:ATT.%hhu,%hhu,%hhu,%hhu", &commandID, &targetAttIdx[0], &targetAttIdx[1], &targetAttIdx[2], &targetAttIdx[3]) != 5)
        {
            return MISSING_OR_INVALID_ATTRIBUTE;
        }

        for (int i = 0; i < 4; i++)
        {
            switch (targetAttIdx[i])
            {
            case 0:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)0;
                break;
            case 1:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)1;
                break;
            case 2:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)2;
                break;
            case 3:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)3;
                break;
            case 4:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)4;
                break;
            case 5:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)5;
                break;
            case 6:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)6;
                break;
            case 7:
                processedHostCmd->att[i] = (SupportedAttenuationCommand_e)7;
                break;
            default:
                return MISSING_OR_INVALID_ATTRIBUTE;
            }
            // for unused attributes, store 0 in the extern struct
            processedHostCmd->requestedPhaseStates[1] = 0;
            processedHostCmd->requestedPhaseStates[2] = 0;
            processedHostCmd->requestedPhaseStates[3] = 0;
            processedHostCmd->requestedPhaseStates[4] = 0;
            processedHostCmd->optBit = 0u;
            processedHostCmd->unit = 0u;
            // chip select [i]
            spi_send(SPI1, processedHostCmd->att[i]);
            // chipselectclear [i]  //send out 4 VGA commands, 1 to each of 4 vgas
        }
        processedHostCmd->processingDone = true; // flag that processing is done
        return OK;
    }

    case HOST_CMD_PS:
    {
        // expected PS cmd format : ID.1:DEG.250:OPT.0:UNIT.12
        uint8_t dummyId = 0u;
        if (sscanf(extractedCmdLine,
                   "ID.%hhu:PS_STATES.%hhu,%hhu,%hhu,%hhu", // expecting 4 values, one for each phase shift
                   &dummyId,
                   &processedHostCmd->requestedPhaseStates[1],
                   &processedHostCmd->requestedPhaseStates[2],
                   &processedHostCmd->requestedPhaseStates[3],
                   &processedHostCmd->requestedPhaseStates[4]))
            ;

        else
        {
            return MISSING_OR_INVALID_ATTRIBUTE;
        }

        uint16_t commandPs1 = MakePSCommand(processedHostCmd->requestedPhaseStates[1], 0b001); // first ps
        uint16_t commandPs2 = MakePSCommand(processedHostCmd->requestedPhaseStates[2], 0b010); // first ps
        uint16_t commandPs3 = MakePSCommand(processedHostCmd->requestedPhaseStates[3], 0b011); // first ps
        uint16_t commandPs4 = MakePSCommand(processedHostCmd->requestedPhaseStates[4], 0b100); // first ps

        spi_send(SPI2, commandPs4);
        spi_send(SPI2, commandPs3);
        spi_send(SPI2, commandPs2);
        spi_send(SPI2, commandPs1);

        
        processedHostCmd->processingDone = true; // flag that processing is done
        return OK;
    } // line 163: closes the PS case
    default:
        return INVALID_COMMAND_ID; // any ID that isn't VGA or PS
    } // line 164: closes the switch
} // NEW: closes processExtractedCmdStr_Uart


//     case HOST_CMD_COMBINED:
//         //expected cmd format:ID.2:ATT.23:DEG.250:OPT.0:UNIT.12
//         uint8_t targetAttIdx = 0u;

//         uint8_t dummyId = 0u;
//         uint8_t dummyId = 0u;
//         if (sscanf(extractedCmdLine,
//                 "ID.%hhu:PS_STATES.%hhu,%hhu,%hhu,%hhu:ATT.%hhu", //expecting 4 values, one for each phase shift
//                 &dummyId,
//                 &processedHostCmd->requestedPhaseStates[1],
//                 &processedHostCmd->requestedPhaseStates[2],
//                 &processedHostCmd->requestedPhaseStates[3],
//                 &processedHostCmd->requestedPhaseStates[4],
//                 &targetAttIdx));

//         else{
//             return MISSING_OR_INVALID_ATTRIBUTE;
//         }

//         switch (targetAttIdx) {
//         case 0:
//             processedHostCmd->att = (SupportedAttenuationCommand_e)0;
//             break;
//         case 1:
//             processedHostCmd->att =(SupportedAttenuationCommand_e)1;
//             break;
//         case 2:
//             processedHostCmd->att = (SupportedAttenuationCommand_e)2;
//             break;
//         case 3:
//             processedHostCmd->att = (SupportedAttenuationCommand_e)3;
//             break;
//         case 4:
//             processedHostCmd->att = (SupportedAttenuationCommand_e)4;
//             break;
//         case 5:
//             processedHostCmd->att = (SupportedAttenuationCommand_e)5;
//             break;
//         case 6:
//             processedHostCmd->att = (SupportedAttenuationCommand_e)6;
//             break;
//         case 7:
//             processedHostCmd->att = (SupportedAttenuationCommand_e)7;
//             break;
//         default:
//             return MISSING_OR_INVALID_ATTRIBUTE;
//         }
//         uint16_t commandPs1 = MakePSCommand( &processedHostCmd->requestedPhaseStates[1], 0, 0b001); //first ps
//         uint16_t commandPs2= MakePSCommand( &processedHostCmd->requestedPhaseStates[2], 0, 0b010); //first ps
//         uint16_t commandPs3= MakePSCommand( &processedHostCmd->requestedPhaseStates[3], 0, 0b011); //first ps
//         uint16_t commandPs4= MakePSCommand( &processedHostCmd->requestedPhaseStates[4], 0, 0b100); //first ps

//         spi_send(SPI2, commandPs4);
//         spi_send(SPI2, commandPs3);
//         spi_send(SPI2, commandPs2);
//         spi_send(SPI2, commandPs1);
//         spi_send(SPI1, processedHostCmd->att); //vga cmd = supportedAttenuationCmd_t
//         processedHostCmd->processingDone = true; //flag that processing is done
//         return OK;
//     default:
//         return INVALID_COMMAND_ID;
//     }
// }

host_cmd_rc_e process_host_cmd_uart(uint8_t *process_buf_ptr, char *extractedCmdLine, processedHostCmd_t *processedHostCmd)
{
    if (process_buf_ptr == NULL)
    {
        return INTERNAL_ERROR;
    }

    uint8_t *buf_start = process_buf_ptr;
    uint16_t i = 0;
    while ((char)*process_buf_ptr != '\n' && i < (DMA_MAX_RX_CMD_LENGTH - 1u))
    {
        extractedCmdLine[i] = (char)*process_buf_ptr;
        process_buf_ptr++; // advances by size of uint8_t, which is 1 byte, so it moves to the next byte in the buffer
        i++;
    }

    if ((char)*process_buf_ptr != '\n' && i == (DMA_MAX_RX_CMD_LENGTH - 1u))
    {
        return MISSING_TERMINATOR;
    }

    extractedCmdLine[i] = '\0';

    // now clear the process buffer
    memset(buf_start, 0, DMA_MAX_RX_CMD_LENGTH);
    return processExtractedCmdStr_Uart(extractedCmdLine, processedHostCmd);
}
*/

// except can DATA payload of 8 bytes if CAN message Identifier passes acceptance filters set up in
// canSetUpAcceptanceFilters(CanTargetMcuMask_e canMCUId_Target)

void setupUART(void){ 
    rcc_periph_clock_enable(RCC_GPIOA); //enable clock for GPIOA
    rcc_periph_clock_enable(RCC_USART1); //enable clock for USART1
    gpio_mode_setup(GPIOA, GPIO_MODE_AF, GPIO_PUPD_NONE, GPIO9 | GPIO10); //PA9 = TX, PA10 = RX
    gpio_set_af(GPIOA, GPIO_AF1, GPIO9 | GPIO10); //set alternate function for PA9 and PA10 to AF1 (USART1)
    usart_set_baudrate(USART1, 115200); //set baudrate to 115200
    usart_set_databits(USART1, 8); //set data bits to 8
    usart_set_stopbits(USART1, USART_STOPBITS_1); //set stop
    usart_set_parity(USART1, USART_PARITY_NONE); //set parity to none
    usart_set_flow_control(USART1, USART_FLOWCONTROL_NONE); //set flow control to none
    usart_set_mode(USART1, USART_MODE_TX_RX); //set mode to TX and RX
    usart_enable(USART1); //enable USART1
}


void checkAndProcessForUARTCommand(char* extractedCmdLine)
{
    while(usart_get_flag(USART1, USART_ISR_RXNE)){ 
        *extractedCmdLine = (uint8_t)usart_recv(USART1); //read the received byte from USART1 and store it in uart_data
        extractedCmdLine++; //increment the pointer to uart_data to store the next received byte in the next location
        if(*extractedCmdLine == '\n'){ //if the received byte is a newline character, process the command
           extractedCmdLine = 0;
           process_host_cmd_can(extractedCmdLine, CAN_CMD_COMBINED);
           const char *successMsg = "Command processed successfully\n";
              while(*successMsg){
                 usart_send_blocking(USART1, *successMsg); //send success message to USART1
                 successMsg++;
                }
                return;
        }
        if(extractedCmdLine > DMA_MAX_RX_CMD_LENGTH){
            extractedCmdLine = 0;
            const char *errorMsg = "Error: Command too long\n";
            while(*errorMsg){
                usart_send_blocking(USART1, *errorMsg); //send error message to USART1
                errorMsg++;
            }
            return;
        }
    }
}

host_cmd_rc_e process_host_cmd_can(uint8_t *can_data, uint32_t canId)
{

    // Command type is carried in CAN ID bits 26-27 (see CanCommandId_e in beamformerCan.h).
    // Mask off every other ID bit (MCU filter bits, common bit) so only the command type is left.
    switch ((CanCommandId_e)(canId & CAN_CMD_TYPE_MASK))
    {

    case (CAN_CMD_PHASE_SHIFTERS):
    {
        // Data format: bytes 0-3 = PS1-PS4 phase states (optimizedPhaseState_e), bytes 4-7 unused.
        // Each desired state (0-255) is looked up in ps_optimum_state to get the
        // 9-bit word (OPT bit + phase) that is closest at 2.4 GHz, then MakePSCommand
        // turns that into the 13-bit SPI word for one phase shifter.
        // PS addresses must match the A0-A3 strapping on RX4 or the chip ignores the word:
        // PS1 (U4) = 0, PS2 (U7) = 1, PS3 (U10) = 2, PS4 (U13) = 5 (A2 + A0).
        uint16_t commandps1 = MakePSCommand(ps_optimum_state[can_data[0]], 0b00000000); 
        uint16_t commandps2 = MakePSCommand(ps_optimum_state[can_data[1]], 0b00000001);
        uint16_t commandps3 = MakePSCommand(ps_optimum_state[can_data[2]], 0b00000010);
        uint16_t commandps4 = MakePSCommand(ps_optimum_state[can_data[3]], 0b00000101);
        
        // RX4: each phase shifter has its own LE, so each one gets its own transaction:
        // LE low -> send its word -> wait until SPI2 is done -> LE high -> LE low.
        // PE44820: LE must rise >= 10 ns after the last clock (the BSY wait covers this)
        // and stay high >= 30 ns (one gpio call at 48 MHz is longer than that).

        //PS1
        gpio_clear(SPI2_PS1_LE_PORT, SPI2_PS1_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps1); 
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS1_LE_PORT, SPI2_PS1_LE_PIN);
        gpio_clear(SPI2_PS1_LE_PORT, SPI2_PS1_LE_PIN);

        //PS2
        gpio_clear(SPI2_PS2_LE_PORT, SPI2_PS2_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps2);
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS2_LE_PORT, SPI2_PS2_LE_PIN);
        gpio_clear(SPI2_PS2_LE_PORT, SPI2_PS2_LE_PIN);
        
        //PS3
        gpio_clear(SPI2_PS3_LE_PORT, SPI2_PS3_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps3); 
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS3_LE_PORT, SPI2_PS3_LE_PIN);
        gpio_clear(SPI2_PS3_LE_PORT, SPI2_PS3_LE_PIN);

        //PS4
        gpio_clear(SPI2_PS4_LE_PORT, SPI2_PS4_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps4);  
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS4_LE_PORT, SPI2_PS4_LE_PIN);
        gpio_clear(SPI2_PS4_LE_PORT, SPI2_PS4_LE_PIN);

        return OK;
    }
    case (CAN_CMD_VGA):
    {
        // Data format: bytes 4-7 = VGA1-VGA4 
        // Uses bytes 4-7 only (VGA1-VGA4). Bytes 0-3 ignored.
        // The attenuation value is already the 8-bit SPI word, so no builder function is needed.

        // Check all 4 VGA bytes before sending any, so a bad byte can't
        // leave the VGAs half-updated.
        // The F0480 reads bits 6-2 as the attenuation in dB (0-23); bits 7, 1
        // and 0 are don't-care. The chip doesn't require them to be 0, but the
        // Pi always sends them as 0 (design choice), so we only accept clean encodings
        // (divisible by 4 and <= 92) to catch malformed CAN data.
        for (int i = 0; i < 4; i++)
        {
            uint8_t vga_byte = can_data[4+i];

            if (vga_byte % 4 != 0 || vga_byte > VGA_MAX_ATTEN_BYTE){
                return MISSING_OR_INVALID_ATTRIBUTE;
            }
        }
        // RX4: each VGA has its own CSB, so each one gets its own transaction:
        // CSB low -> send its byte -> wait until SPI1 is done -> CSB high.
        // spi_send returns before the bits leave the pin, so we must wait on
        // the BSY flag before raising CSB, or the VGA gets a cut-off byte.
        // Byte 4 = VGA1 (PC0) ... byte 7 = VGA4 (PC3).

        //VGA1
        gpio_clear(SPI1_VGA1_CSB_PORT, SPI1_VGA1_CSB_PIN);
        spi_send(SPI1, can_data[4]);
        // wait for the byte to finish before raising CSB
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA1_CSB_PORT, SPI1_VGA1_CSB_PIN);

        //VGA2
        gpio_clear(SPI1_VGA2_CSB_PORT, SPI1_VGA2_CSB_PIN);
        spi_send(SPI1, can_data[5]);
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA2_CSB_PORT, SPI1_VGA2_CSB_PIN);

        //VGA3
        gpio_clear(SPI1_VGA3_CSB_PORT, SPI1_VGA3_CSB_PIN);
        spi_send(SPI1, can_data[6]);
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA3_CSB_PORT, SPI1_VGA3_CSB_PIN);

        //VGA4
        gpio_clear(SPI1_VGA4_CSB_PORT, SPI1_VGA4_CSB_PIN);
        spi_send(SPI1, can_data[7]);
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA4_CSB_PORT, SPI1_VGA4_CSB_PIN);

        return OK;
    }
    case (CAN_CMD_COMBINED):
    {
        // Data format: bytes 0-3 = PS1-PS4 phase states, bytes 4-7 = VGA1-VGA4
        // Check the VGA bytes before sending anything, so a bad byte can't leave
        // the phase shifters updated but the VGAs not.
        // (PS bytes need no check: every 0-255 value is a valid state.)
        for (int i = 0; i < 4; i++)
        {
            uint8_t vga_byte = can_data[4+i];

            if (vga_byte % 4 != 0 || vga_byte > VGA_MAX_ATTEN_BYTE){
                return MISSING_OR_INVALID_ATTRIBUTE;
            }
        }

        // PS addresses must match the A0-A3 strapping on RX4 or the chip ignores the word:
        // PS1 (U4) = 0, PS2 (U7) = 1, PS3 (U10) = 2, PS4 (U13) = 5 (A2 + A0).
        uint16_t commandps1 = MakePSCommand(ps_optimum_state[can_data[0]], 0b00000000); 
        uint16_t commandps2 = MakePSCommand(ps_optimum_state[can_data[1]], 0b00000001);
        uint16_t commandps3 = MakePSCommand(ps_optimum_state[can_data[2]], 0b00000010);
        uint16_t commandps4 = MakePSCommand(ps_optimum_state[can_data[3]], 0b00000101);
        
        // Each phase shifter: LE low -> send its word -> wait until SPI2 is done -> LE high -> LE low.
        // The LE pulse applies the word (see CAN_CMD_PHASE_SHIFTERS for timing).

        //PS1
        gpio_clear(SPI2_PS1_LE_PORT, SPI2_PS1_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps1); 
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS1_LE_PORT, SPI2_PS1_LE_PIN);
        gpio_clear(SPI2_PS1_LE_PORT, SPI2_PS1_LE_PIN);

        //PS2
        gpio_clear(SPI2_PS2_LE_PORT, SPI2_PS2_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps2);
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS2_LE_PORT, SPI2_PS2_LE_PIN);
        gpio_clear(SPI2_PS2_LE_PORT, SPI2_PS2_LE_PIN);
        
        //PS3
        gpio_clear(SPI2_PS3_LE_PORT, SPI2_PS3_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps3); 
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS3_LE_PORT, SPI2_PS3_LE_PIN);
        gpio_clear(SPI2_PS3_LE_PORT, SPI2_PS3_LE_PIN);

        //PS4
        gpio_clear(SPI2_PS4_LE_PORT, SPI2_PS4_LE_PIN); // LE low before shifting
        spi_send(SPI2, commandps4);  
        while (SPI_SR(SPI2) & SPI_SR_BSY);
        gpio_set(SPI2_PS4_LE_PORT, SPI2_PS4_LE_PIN);
        gpio_clear(SPI2_PS4_LE_PORT, SPI2_PS4_LE_PIN);

        // Each VGA: CSB low -> send its byte -> wait until SPI1 is done -> CSB high.
        // Byte 4 = VGA1 (PC0) ... byte 7 = VGA4 (PC3).
        
        //VGA1
        gpio_clear(SPI1_VGA1_CSB_PORT, SPI1_VGA1_CSB_PIN);
        spi_send(SPI1, can_data[4]);
        // wait for the byte to finish before raising CSB
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA1_CSB_PORT, SPI1_VGA1_CSB_PIN);

        //VGA2
        gpio_clear(SPI1_VGA2_CSB_PORT, SPI1_VGA2_CSB_PIN);
        spi_send(SPI1, can_data[5]);
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA2_CSB_PORT, SPI1_VGA2_CSB_PIN);

        //VGA3
        gpio_clear(SPI1_VGA3_CSB_PORT, SPI1_VGA3_CSB_PIN);
        spi_send(SPI1, can_data[6]);
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA3_CSB_PORT, SPI1_VGA3_CSB_PIN);

        //VGA4
        gpio_clear(SPI1_VGA4_CSB_PORT, SPI1_VGA4_CSB_PIN);
        spi_send(SPI1, can_data[7]);
        while (SPI_SR(SPI1) & SPI_SR_BSY);
        gpio_set(SPI1_VGA4_CSB_PORT, SPI1_VGA4_CSB_PIN);

        return OK;
    }
    default:
        return INVALID_COMMAND_ID;
    }
}
