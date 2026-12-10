#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/init.h>

#define OLED_RES_PORT    DEVICE_DT_GET(DT_NODELABEL(gpiob))
#define OLED_RES_PIN     1
#define OLED_DC_PIN      2
#define OLED_CS_PIN      11
#define OLED_VBATC_PIN   0 
#define OLED_VDDC_PORT   DEVICE_DT_GET(DT_NODELABEL(gpioc))
#define OLED_VDDC_PIN    5

static int oled_power_sequence(void)
{
    const struct device *gpiob = DEVICE_DT_GET(DT_NODELABEL(gpiob));
    const struct device *gpioc = DEVICE_DT_GET(DT_NODELABEL(gpioc));
    if (!device_is_ready(gpiob) || !device_is_ready(gpioc)) {
        return -ENODEV;
    }
    gpio_pin_configure(gpiob, OLED_RES_PIN, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpiob, OLED_DC_PIN, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpioc, OLED_VDDC_PIN, GPIO_OUTPUT_HIGH);
    gpio_pin_configure(gpiob, OLED_VBATC_PIN, GPIO_OUTPUT_HIGH);
    k_msleep(1);
    gpio_pin_set(gpioc, OLED_VDDC_PIN, 0);
    k_msleep(1);
    gpio_pin_set(gpiob, OLED_VBATC_PIN, 0); 
    k_msleep(100);

    return 0;
}
SYS_INIT(oled_power_sequence, POST_KERNEL, 0);