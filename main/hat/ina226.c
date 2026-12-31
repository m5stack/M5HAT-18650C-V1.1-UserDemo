#include "hat/ina226.h"
#include "hat/bus.h"

#define INA_CONFIG 0x4927  // 16 averages, 1.1 ms per channel, continuous

static bool ina_read(HatPower *power, uint8_t reg, uint16_t *out)
{
    uint8_t buf[2];
    if (!read_bytes(power->ina, reg, buf, 2)) return false;
    *out = (buf[0] << 8) | buf[1];
    return true;
}

Sample sample_cell(HatPower *power)
{
    uint16_t config, shunt, vbus;
    if (!power->ina_ready) {
        uint16_t maker, die;
        if (i2c_master_probe(power->bus, INA_ADDR, 15) != ESP_OK || !ina_read(power, 0xfe, &maker) || maker != 0x5449 ||
            !ina_read(power, 0xff, &die) || (die >> 4) != 0x226)
            return (Sample){0};
        uint8_t setup[]  = {0, INA_CONFIG >> 8, INA_CONFIG & 0xff};
        power->ina_ready = i2c_master_transmit(power->ina, setup, sizeof(setup), 15) == ESP_OK;
        return (Sample){0};  // wait for one complete conversion
    }
    if (!ina_read(power, 0, &config) || config != INA_CONFIG || !ina_read(power, 1, &shunt) ||
        !ina_read(power, 2, &vbus) || vbus > 0x7fff) {
        power->ina_ready = false;
        return (Sample){0};
    }
    // IN+ and VBUS at VBAT, IN- at VBAT_OUT. 2.5 uV / 10 mOhm = 0.25 mA.
    float volts = vbus * 0.00125f;
    float ma    = (int16_t)shunt * 0.25f;
    return (Sample){volts, ma, volts * ma * 0.001f, true};
}
