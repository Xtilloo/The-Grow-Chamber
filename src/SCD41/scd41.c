#include "scd41.h"

void SCD41_StartPeriodicMeasurement(void) {
    // SCD41 start_periodic_measurement
    uint8_t cmd_start[2] = {0x21, 0xB1};

    // Initialize periodic measurement
    I2C_SendData(I2C1, SCD41_ADDRESS, cmd_start, 2);
}

int SCD41_ReadMeasurements(float *co2, float *temp, float *rh) {
    uint8_t receive_data[9] = {0};
    uint8_t cmd_read[2] = {0xEC, 0x05}; // SCD41 read_measurement

    if (I2C_SendData(I2C1, 0x62, cmd_read, 2) == 0) {
        // Write transaction was successful
        delay_ms(5); // Short delay after writing

        if (I2C_ReceiveData(I2C1, 0x62, receive_data, 9) == 0) {
            // Read transaction was successful

            *co2 = ((uint16_t)receive_data[0] << 8) | receive_data[1];

            uint16_t raw_temp =
                ((uint16_t)receive_data[3] << 8) | receive_data[4];
            *temp = (-45 + ((int32_t)raw_temp * 175) / 65536.0);

            *rh = 100 * (((uint16_t)receive_data[6] << 8) | receive_data[7]) /
                  65536.0;

            return 0;

        } else {
            return -1;
        }
    } else {
        return -1;
    }
}