/*
 * \brief Source file for JbdBms class
 * \author rahmaevao and boboxx
 * \version 0.3
 * \date September 2019
 * https://github.com/rahmaevao/JbdBms/commit/831f9186d93d02b18e2886764bd58ab8fd5e7546
 *
 * Modified by @d4rken to work with JBD BMS AP21S001
 */

#include "JbdBms.h"
#include <Config.h>

JbdBms::JbdBms(HardwareSerial *t_hardwareSerial) {
    m_port = t_hardwareSerial;
    m_hwserial = true;
    static_cast<HardwareSerial *>(m_port)->begin(9600);
}

JbdBms::JbdBms(SoftwareSerial *t_softwareSerial) {
    m_port = t_softwareSerial;
    m_hwserial = false;
    static_cast<SoftwareSerial *>(m_port)->begin(9600);
}

JbdBms::JbdBms(int rx, int tx) {
    SoftwareSerial mySerial(rx, tx);
    m_port = &mySerial;
    m_hwserial = false;
    static_cast<SoftwareSerial *>(m_port)->begin(9600);
}

/*!
 * \brief Reading basic data from bms
 * \retval status of reading
 */
bool JbdBms::readBmsData() {
    uint8_t responce[BMS_LEN_RESPONCE];

    sendReqBasicMessage();
    readResponce(responce);

    if (checkCheckSumRecieve(responce) == true) {
        parseReqBasicMessage(responce);
    } else {
        return false;
    }
    return true;
}
/*!
 * \brief Reading pack data from bms
 * \retval status of reading
 */
bool JbdBms::readPackData() {
    uint8_t responce[BMS_LEN_RESPONCE];

    sendCellMessage();
    readResponce(responce);

    if (checkCheckSumRecieve(responce) == true) {
        parseReqPackMessage(responce);
    } else {
        return false;
    }
    return true;
}

float JbdBms::getVoltage() { return m_voltage; }

float JbdBms::getCurrent() { return m_current; }

float JbdBms::getChargePercentage() { return m_chargePercentage; }
uint16_t JbdBms::getProtectionState() { return m_protectionState; }

uint16_t JbdBms::getCycle() { return m_cycle; }

/**
 * \Onboard Temp Probe
 */
float JbdBms::getTemp1() { return m_Temp1; }

/**
 * \External Temp Probe 1
 */
float JbdBms::getTemp2() { return m_Temp2; }

/**
 * \External Temp Probe 2
 */
float JbdBms::getTemp3() { return m_Temp3; }

/**
 * \Residual Capacity in Ah
 */
float JbdBms::getResidualCapacity() { return m_residualCapacity; }

/**
 * \Nominal Capacity in Ah
 */
float JbdBms::getNominalCapacity() { return m_nominalCapacity; }

/**
 * \FET Status (bit0: charge FET, bit1: discharge FET)
 */
uint8_t JbdBms::getFetStatus() { return m_fetStatus; }

packCellInfoStruct JbdBms::getPackCellInfo() { return m_packCellInfo; }

/*!
 * \brief Control BMS MOSFET states (charge and discharge)
 * \param[in] chargeOn true to enable charge MOSFET, false to disable
 * \param[in] dischargeOn true to enable discharge MOSFET, false to disable
 * \retval true if command was sent successfully
 * 
 * jbd protocol: https://github.com/syssi/esphome-jbd-bms/blob/main/docs/Jiabaida.communication.protocol.pdf
 * JBD BMS MOSFET Control Command:
 * Format: DD 5A E1 02 00 [FET_CMD] [CHECKSUM_H] [CHECKSUM_L] 77
 * 0x00: Release software from closing MOS
 * 0x01: Software shutdown the charging MOS, release software to shutdown the discharging MOS.
 * 0x02: Software shutdown the discharging MOS, release software to shutdown the charging MOS.
 * 0x03: Software shutdown the charging/discharging MOS at the same time
 */
bool JbdBms::setMosfetControl(bool chargeOn, bool dischargeOn) {
    uint8_t message[9];

    message[0] = 0xDD;  // Start byte
    message[1] = 0x5A;  // Write command identifier
    message[2] = 0xE1;  // MOSFET control command
    message[3] = 0x02;  // Data length (2 bytes)
    message[4] = 0x00;  // Data content prefix

    // Determine FET command based on desired states
    // 0x00: Both MOSFETs ON (release software from closing MOS)
    // 0x01: Charge OFF, Discharge ON (shutdown charging MOS, release discharging MOS)
    // 0x02: Discharge OFF, Charge ON (shutdown discharging MOS, release charging MOS)
    // 0x03: Both MOSFETs OFF (shutdown both)
    uint8_t fetCmd;
    if (chargeOn && dischargeOn) {
        fetCmd = 0x00;  // Both ON
    } else if (!chargeOn && dischargeOn) {
        fetCmd = 0x01;  // Charge OFF, Discharge ON
    } else if (chargeOn && !dischargeOn) {
        fetCmd = 0x02;  // Discharge OFF, Charge ON
    } else {
        fetCmd = 0x03;  // Both OFF
    }
    message[5] = fetCmd;

    // Calculate checksum for write command
    // Checksum = 0x10000 - (sum of bytes from index 2 to 5)
    uint16_t sum = 0;
    for (int i = 2; i <= 5; i++) {
        sum += message[i];
    }
    uint16_t checksum = 0x10000 - sum;

    message[6] = (checksum >> 8) & 0xFF;  // Checksum high byte
    message[7] = checksum & 0xFF;          // Checksum low byte
    message[8] = 0x77;  // End byte

    // Send the message
    size_t bytesWritten = m_port->write(message, 9);

    // Small delay to allow BMS to process
    delay(100);

    return (bytesWritten == 9);
}

void JbdBms::sendReqBasicMessage() {
    uint8_t reqMessage[] = {0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77};
    m_port->write(reqMessage, 7);
}

void JbdBms::sendCellMessage() {
    uint8_t reqMessage[] = {0xDD, 0xA5, 0x04, 0x00, 0xFF, 0xFC, 0x77};
    m_port->write(reqMessage, 7);
}

/*!
 * \brief Send raw message to BMS
 * \param[in] t_message Raw message buffer to send
 * \param[in] t_length Length of the message
 * \retval true if message was written successfully
 */
bool JbdBms::sendReqRawMessage(uint8_t* t_message, uint8_t t_length) {
    if (t_message == nullptr || t_length == 0) {
        return false;
    }

    size_t bytesWritten = m_port->write(t_message, t_length);
    return (bytesWritten == t_length);
}

// jbd protocol: https://github.com/syssi/esphome-jbd-bms/blob/main/docs/Jiabaida.communication.protocol.pdf
// check sum 4byte: 0,1,2,3
// voltage: 2byte 4,5(unit: 10mV)
// current: 2byte 6,7(unit: 10mA)
// residual capacity: 2byte 8,9 (unit: 10mAh)
// nominal capacity: 2byte 10,11(unit: 10mAh)
// cycle life: 2byte  12,13
// product date: 2byte 14,15
// balance status: 2byte 16,17
// balance status_high: 2byte 18,19
// protection status: 2byte 20,21
// version: 1byte 22
// RSOC: 1byte 23 (State of Charge percentage)
// FET status: 1byte 24 (bit0: charge FET, bit1: discharge FET)
// number of cells: 1byte 25
// number of temp sensors: 1byte 26
// temp sensors: 2byte each 27,28 (probe1), 29,30 (probe2), 31,32 (probe3)
void JbdBms::parseReqBasicMessage(uint8_t *t_message) {
    m_voltage = (float)convertTwoIntsToUint16(t_message[4], t_message[5]) / 100; // unit: V
    m_current = ((float)convertTwoIntsToInt16(t_message[6], t_message[7])) / 100; // unit: A
    m_residualCapacity = (float)convertTwoIntsToUint16(t_message[8], t_message[9]) / 100;  // Convert 10mAh to Ah
    m_nominalCapacity = (float)convertTwoIntsToUint16(t_message[10], t_message[11]) / 100; // Convert 10mAh to Ah
    m_cycle = convertTwoIntsToUint16(t_message[12], t_message[13]);
    m_protectionState = convertTwoIntsToUint16(t_message[20], t_message[21]);
    m_chargePercentage = t_message[23];
    m_fetStatus = t_message[24];
    m_Temp1 = (((float)convertTwoIntsToUint16(t_message[27], t_message[28])) - 2731) / 10.00f;
    m_Temp2 = (((float)convertTwoIntsToUint16(t_message[29], t_message[30])) - 2731) / 10.00f;
    m_Temp3 = (((float)convertTwoIntsToUint16(t_message[31], t_message[32])) - 2731) / 10.00f;
}

void JbdBms::parseReqPackMessage(uint8_t *t_message) {  // packCellInfoStruct * t_packCellInfo) {
    uint16_t _cellSum = 0;
    uint16_t _CellLow = 5000;  // 5v
    uint16_t _CellHigh = 0;

    m_packCellInfo.NumOfCells = t_message[3] / 2;  // Data length * 2 is number of cells !!!!!!

    byte offset = 4;
    for (byte i = 0; i < m_packCellInfo.NumOfCells; i++) {
        m_packCellInfo.CellVoltage[i] = ((uint16_t)convertTwoIntsToUint16(
            t_message[i * 2 + offset], t_message[i * 2 + 1 + offset]));  // Data length * 2 is number of cells !!!!!!

        _cellSum += m_packCellInfo.CellVoltage[i];

        if (m_packCellInfo.CellVoltage[i] > _CellHigh) {
            _CellHigh = m_packCellInfo.CellVoltage[i];
        }
        if (m_packCellInfo.CellVoltage[i] < _CellLow) {
            _CellLow = m_packCellInfo.CellVoltage[i];
        }

        m_packCellInfo.CellLow = _CellLow;
        m_packCellInfo.CellHigh = _CellHigh;
        m_packCellInfo.CellDiff = _CellHigh - _CellLow;  // Resolution 10 mV -> convert to volts
        m_packCellInfo.CellAvg = _cellSum / m_packCellInfo.NumOfCells;
    }
}

bool JbdBms::readResponce(uint8_t *t_outMessage) {
#if BMS_MOCK_MODE
    // Mock data from real BMS responses (from mock/mock.txt)
    // Basic message responses (command 0x03)
    static const uint8_t mockBasicData[3][BMS_LEN_RESPONCE] = {
        {0xDD, 0x03, 0x00, 0x26, 0x14, 0xFC, 0xFF, 0x6C, 0x30, 0x77, 0x32, 0xC8, 0x00, 0xE9, 0x30, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0x63, 0x03, 0x10, 0x03, 0x0B, 0x43, 0x0B, 0x16, 0x0B, 0x27, 0x00, 0x00, 0x00, 0x30, 0xC0, 0x30, 0x77, 0x00, 0x00, 0xF6, 0xBA, 0x77},
        {0xDD, 0x03, 0x00, 0x26, 0x14, 0xFB, 0xFF, 0x71, 0x30, 0x74, 0x32, 0xC8, 0x00, 0xE9, 0x30, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0x63, 0x03, 0x10, 0x03, 0x0B, 0x43, 0x0B, 0x16, 0x0B, 0x27, 0x00, 0x00, 0x00, 0x30, 0xC0, 0x30, 0x74, 0x00, 0x00, 0xF6, 0xBC, 0x77},
        {0xDD, 0x03, 0x00, 0x26, 0x11, 0xFA, 0xFF, 0x71, 0x30, 0x73, 0x32, 0xC8, 0x00, 0xE9, 0x30, 0xC4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x76, 0x63, 0x03, 0x10, 0x03, 0x0B, 0x42, 0x0B, 0x15, 0x0B, 0x27, 0x00, 0x00, 0x00, 0x30, 0xC0, 0x30, 0x73, 0x00, 0x00, 0xF6, 0xC1, 0x77}
    };

    // Cell message responses (command 0x04)
    static const uint8_t mockCellData[3][BMS_LEN_RESPONCE] = {
        {0xDD, 0x04, 0x00, 0x20, 0x0D, 0x51, 0x0C, 0xF9, 0x0D, 0x06, 0x0C, 0xFF, 0x0D, 0x2F, 0x0C, 0xFC, 0x0D, 0x03, 0x0D, 0x0B, 0x0D, 0x0C, 0x0D, 0x50, 0x0D, 0x1E, 0x0C, 0xFA, 0x0D, 0x3B, 0x0D, 0x49, 0x0D, 0x58, 0x0D, 0x0E, 0xF9, 0x2E, 0x77, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        {0xDD, 0x04, 0x00, 0x20, 0x0D, 0x4D, 0x0C, 0xF7, 0x0D, 0x05, 0x0C, 0xFF, 0x0D, 0x2E, 0x0C, 0xFC, 0x0D, 0x01, 0x0D, 0x0B, 0x0D, 0x0C, 0x0D, 0x4D, 0x0D, 0x1C, 0x0C, 0xF9, 0x0D, 0x38, 0x0D, 0x49, 0x0D, 0x56, 0x0D, 0x0D, 0xF9, 0x44, 0x77, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        {0xDD, 0x04, 0x00, 0x20, 0x0D, 0x4D, 0x0C, 0xF9, 0x0D, 0x07, 0x0C, 0xFF, 0x0D, 0x2D, 0x0C, 0xFA, 0x0D, 0x03, 0x0D, 0x0A, 0x0D, 0x0C, 0x0D, 0x4C, 0x0D, 0x1D, 0x0C, 0xFA, 0x0D, 0x38, 0x0D, 0x47, 0x0D, 0x55, 0x0D, 0x0D, 0xF9, 0x44, 0x77, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}
    };

    // Determine which mock data to use based on last command sent
    // Check if this is a basic data request (0x03) or cell data request (0x04)
    const uint8_t* mockData;
    if (t_outMessage == nullptr) {
        // Default to basic data
        mockData = mockBasicData[m_mockDataIndex % 3];
    } else {
        // Use the command type to decide - we'll assume alternating calls
        static bool lastWasBasic = true;
        if (lastWasBasic) {
            mockData = mockBasicData[m_mockDataIndex % 3];
        } else {
            mockData = mockCellData[m_mockDataIndex % 3];
        }
        lastWasBasic = !lastWasBasic;
        if (lastWasBasic) {
            m_mockDataIndex++; // Increment only after full cycle
        }
    }

    // Copy mock data to output
    for (uint8_t i = 0; i < BMS_LEN_RESPONCE; i++) {
        t_outMessage[i] = mockData[i];
    }

    Serial.println("Mock mode: Using mock BMS data");
    return true;
#else
    // Real serial port reading
    uint8_t i = 0;
    bool findBeginByte = false;
    uint32_t statrTime = millis();
    while (i <= BMS_LEN_RESPONCE - 1) {
        if (abs((millis() - statrTime) > getMaxTimeout())) {
            return false;
        }
        if (m_port->available() > 0) {
            // if (Serial2.available() > 0) {
            uint8_t thisByte = m_port->read();
            // uint8_t thisByte = Serial2.read();
            if (thisByte == 0xDD) {
                findBeginByte = true;
            }
            if (findBeginByte) {
                t_outMessage[i] = thisByte;
                // Serial.println(String(i)+"=" + String(thisByte));
                i++;
            }
        }
    }
    return true;
#endif
}

/**
 * \brief Compute and cheking check sum in message
 * \param [in] t_message
 * \return Fact of passing the test:
 *  true - check passed;
 *  false - check not passed
 */
bool JbdBms::checkCheckSumRecieve(uint8_t *t_message) {
#if BMS_MOCK_MODE
    // In mock mode, skip checksum validation since we trust the hardcoded data
    return true;
#else
    uint16_t checkSumCompute;
    uint16_t checkSumAccepted;
    uint8_t lengthData;
    uint8_t startIndexCS;

    if (t_message[2] != 0)  // Status OK
        return false;

    lengthData = t_message[3];
    checkSumCompute = computeCrc16JbdChina(t_message, BMS_LEN_RESPONCE);
    startIndexCS = lengthData + 4;

    checkSumAccepted = (t_message[startIndexCS] << 8) | t_message[startIndexCS + 1];

    if (checkSumCompute != checkSumAccepted) return false;
    return true;
#endif
}

/**
 * \brief Compute check sum in message for JBD protocol semiModbus :)
 * \param[in] puchMsg Message buffer containing binary data to be used for
 *            generating the CRC.
 * \param[in] usDataLen The quantity of bytes in the message buffer.
 * \return The function returns the CRC.
 */
uint16_t JbdBms::computeCrc16JbdChina(uint8_t *puchMsg, uint8_t usDataLen) {
    uint8_t lengthData = puchMsg[3];

    uint16_t summa = 0;

    for (int i = 4; i < lengthData + 4; i++) summa = summa + puchMsg[i];

    uint16_t checkSum = (summa + lengthData - 1) ^ 0xFFFF;
    return checkSum;
}

uint32_t JbdBms::getMaxTimeout() { return 100; }

int16_t JbdBms::convertTwoIntsToInt16(int highbyte, int lowbyte) {
    int16_t value = convertTwoIntsToUint16(highbyte, lowbyte);
    if (value & 0b1000000000000000)  // Test for positive / negative with bit mask
    {
        value = ~value;
        value = value * -1;
    }
    return value;
}

/**
 * \brief Build one uint16_t out of two uint8_t
 */
uint16_t JbdBms::convertTwoIntsToUint16(int highbyte, int lowbyte)  // turns two bytes into a single long integer
{
    uint16_t a16bitvar = (highbyte);
    a16bitvar <<= 8;                    // Left shift 8 bits,
    a16bitvar = (a16bitvar | lowbyte);  // OR operation, merge the two
    return a16bitvar;
}
