#include "mpu.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

#define I2C_SDA      21
#define I2C_SCL      22
#define MPU_ADDR     0x68
#define REG_PWR_MGMT 0x6B
#define REG_ACCEL    0x3B

static const char *TAG = "MPU";
static i2c_master_dev_handle_t dev;

void mpu_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    i2c_new_master_bus(&bus_cfg, &bus);

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = MPU_ADDR,
        .scl_speed_hz = 100000,
    };
    i2c_master_bus_add_device(bus, &dev_cfg, &dev);

    // probudi cip iz sleep moda
    uint8_t wake[2] = { REG_PWR_MGMT, 0x00 };
    esp_err_t r = i2c_master_transmit(dev, wake, 2, 1000);
    if (r == ESP_OK) {
        ESP_LOGI(TAG, "MPU6050 probudjen OK");
    } else {
        ESP_LOGE(TAG, "MPU6050 NE reagira!");
    }
}

void mpu_citaj(float *ax, float *ay, float *az, float *gx, float *gy, float *gz)
{
    uint8_t reg = REG_ACCEL;
    uint8_t data[14];  // accel(6) + temp(2) + gyro(6)

    i2c_master_transmit_receive(dev, &reg, 1, data, 14, 1000);

    int16_t raw_ax = (data[0] << 8) | data[1];
    int16_t raw_ay = (data[2] << 8) | data[3];
    int16_t raw_az = (data[4] << 8) | data[5];
    // data[6] i data[7] su temperatura netreba
    int16_t raw_gx = (data[8]  << 8) | data[9];
    int16_t raw_gy = (data[10] << 8) | data[11];
    int16_t raw_gz = (data[12] << 8) | data[13];

    // accel ±2g default dijeli s 16384 
    *ax = raw_ax / 16384.0f;
    *ay = raw_ay / 16384.0f;
    *az = raw_az / 16384.0f;

    // gyro ±250°/s default dijeli s 131 
    *gx = raw_gx / 131.0f;
    *gy = raw_gy / 131.0f;
    *gz = raw_gz / 131.0f;
}