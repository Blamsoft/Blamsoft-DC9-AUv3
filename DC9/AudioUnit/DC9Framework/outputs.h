// DC-9 Overdrive Outputs
// Copyright 2013 Blamsoft, Inc.
class outputs_t {
public:
    // custom_properties
    double check_led;
    // cv out values
    // constructor
    outputs_t(void) :
        check_led(0.0)
    {}
    // copy
    void copy(outputs_t *newData) {
        check_led = newData->check_led;
    }
};


