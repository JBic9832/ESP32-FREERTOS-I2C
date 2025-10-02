#include <stdint.h>
#include <string.h>
#include "driver/i2c_master.h"

#define I2C_MASTER_SDA 21
#define I2C_MASTER_SCL 22

typedef struct {
    uint8_t column;
    uint8_t page;
    uint8_t bit_offset;
} Pixel_t;

void send_commands(uint8_t *commands, i2c_master_dev_handle_t dh, size_t len) {
    uint8_t buf[len + 1];
    buf[0] = 0x00;
    memcpy(&buf[1], commands, len);
    i2c_master_transmit(dh, buf, sizeof(buf), -1);
}

void send_data(uint8_t *data, i2c_master_dev_handle_t dh, size_t len) {
    uint8_t buf[len + 1];
    buf[0] = 0x40;
    memcpy(&buf[1], data, len);
    i2c_master_transmit(dh, buf, sizeof(buf), -1);
}

Pixel_t CalculatePixelLocation(uint8_t x, uint8_t y) {
    Pixel_t pixel;

    pixel.column     = x;
    pixel.page       = y / 8;
    pixel.bit_offset = y % 8;

    return pixel;
}

void app_main(void)
{
    i2c_master_bus_config_t i2c_config = {
        .clk_source        = I2C_CLK_SRC_DEFAULT,
        .i2c_port          = -1,
        .scl_io_num        = I2C_MASTER_SCL,
        .sda_io_num        = I2C_MASTER_SDA,
        .glitch_ignore_cnt = 7,
        // No need to enable internal pullups as the SSD1306 I have already has pullups for i2c
    };

    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_config, &bus_handle));

    i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = 0x3C,
        .scl_speed_hz    = 100000,
    };

    i2c_master_dev_handle_t device_handle;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &device_config, &device_handle));

    uint8_t commands[] = {
        0xAE, // Display OFF
        0xD5, // Set display clock div
        0x80, // Suggested ratio
        0xA8, // Set multiplex
        0x3F, // 1/64 duty
        0xD3, // Set display offset
        0x00, // No offset
        0x40, // Set start line
        0x8D, // Charge pump
        0x14, // Enable
        0x20, // Memory mode
        0x00, // Horizontal addressing
        0xA0, // Seg remap
        0xC0, // COM scan dec
        0xDA, // COM pins
        0x12,
        0x81, // Contrast
        0x7F,
        0xD9, // Pre-charge
        0xF1,
        0xDB, // VCOM detect
        0x40,
        0xA4, // Resume RAM
        0xA6, // Normal display
        0xAF, // Display ON
        0x2E, // Deactivate scroll (Prevent ram corruption)
    };

    uint8_t page_and_col_to_zero[] = {
        0x21,
        0x00,
        0x7F,

        0x22,
        0x00,
        0x07
    };

    uint8_t framebuffer[1024];
    memset(framebuffer, 0, sizeof(framebuffer));

    send_commands(commands, device_handle, sizeof(commands) / sizeof(uint8_t));
    send_commands(page_and_col_to_zero, device_handle, sizeof(page_and_col_to_zero) / sizeof(uint8_t));
    // initial clear
    send_data(framebuffer, device_handle, sizeof(framebuffer) / sizeof(uint8_t));

    uint8_t x = 0;
    uint8_t y = 0;
    uint8_t speed = 2;
    Pixel_t last_pixel = CalculatePixelLocation(0, 0);

    while (1) {
        Pixel_t pixel = CalculatePixelLocation(x, y);

        uint16_t index = pixel.page * 128 + pixel.column;
        uint16_t last_index = last_pixel.page * 128 + last_pixel.column;

        // clear last pixel
        framebuffer[last_index] &= ~(1 << last_pixel.bit_offset);
        // set new pixel
        framebuffer[index] |= 1 << pixel.bit_offset;

        send_data(framebuffer, device_handle, sizeof(framebuffer) / sizeof(uint8_t));

        last_pixel = CalculatePixelLocation(x, y);

        if (x + speed < 127) {
            x += speed;
        } else {
            x = 0;
            y += 1;
        }
    }
}
