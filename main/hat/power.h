#pragma once

#include "hat/hat.h"

typedef struct {
    Charger before, target;
    unsigned sequence;
    bool cancel;
} Request;

typedef enum { BOOST_IDLE, BOOST_ARM, BOOST_POLL } BoostStage;
typedef struct {
    Sample cell;
    uint32_t captured_ms;
    Charger cfg;
    bool online, input, host_charging, boost, cd, dpm, safety_error;
    uint8_t safety;
    uint8_t state, fault, boost_fault;
    float host_volts;
    bool host_supplied, host_enabled;
    Status status;
    PowerResult result;
    uint8_t result_boost_fault;
    unsigned sequence;
} Reading;

// A single worker owns the devices and every in-flight power transaction.
typedef struct {
    i2c_master_bus_handle_t bus;
    i2c_master_dev_handle_t ina, aw, pm;
    bool ina_ready, aw_ready;
    Charger applied, preferred;
    uint8_t safety;
    struct {
        BoostStage stage;
        TickType_t next, started;
        unsigned polls;
        Request request;
    } startup;
} HatPower;

Status classify(const Reading *r);
void sample_power(HatPower *power, Reading *r);
PowerResult apply_request(HatPower *power, Reading *r, Request cmd);
PowerResult boost_step(HatPower *power, Reading *r);
