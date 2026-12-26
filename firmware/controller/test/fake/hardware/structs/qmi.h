#pragma once
#include <stdint.h>
extern struct fake_qmi { struct { uint32_t timing, rcmd, rfmt; } m[2]; } *qmi_hw;
