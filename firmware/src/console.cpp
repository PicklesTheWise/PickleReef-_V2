#include "console.h"

#include <Arduino.h>

#include "mcf8316_regs.h"

namespace {

char line[96];
size_t len = 0;

const char* const kNames[3] = {"return pump (p)", "gyre A (a)", "gyre B (b)"};

int driveIndex(const char* s) {
    if (!s) return -1;
    switch (s[0]) {
        case 'p': case 'P': return 0;
        case 'a': case 'A': return 1;
        case 'b': case 'B': return 2;
        default: return -1;
    }
}

void help() {
    Serial.println(
        "Drive letters: p = return pump, a = gyre A, b = gyre B\n"
        "  status              every drive: address, supply, state, faults\n"
        "  rd <d> <reg>        read a 32-bit register (hex), e.g. rd p a4\n"
        "  wr <d> <reg> <val>  write a 32-bit register (hex) - shadow/RAM only\n"
        "  dump <d>            print the shadow registers 0x80-0xAE\n"
        "  load <d>            EEPROM -> shadow registers\n"
        "  save <d>            shadow registers (with the reliability profile) -> EEPROM (motor stopped)\n"
        "  profile             is every drive holding the reliability profile? (fault retry, AVS, OVP...)\n"
        "  maxspeed <d> <rpm> <pole pairs>   set MAX_SPEED (CLOSED_LOOP4)\n"
        "  mpet <d>            measure R, L, Ke and mechanics into the shadow registers (the motor spins)\n"
        "  params <d>          MPET results (MTR_PARAMS)\n"
        "  clear               clear every drive's faults\n"
        "  scan                look for the drive chips again");
}

void status(Esp32Hal& hal) {
    for (int i = 0; i < 3; ++i) {
        Esp32Hal::Drive& d = hal.driveBlock(i);
        const reef::DriveInfo& in = d.info;
        Serial.printf("%-16s ", kNames[i]);
        if (in.monitor) Serial.printf("%5.2f V %5.3f A %5.1f W  ", in.volts, in.amps, in.volts * in.amps);
        else Serial.print("INA226 missing         ");
        if (!in.present) {
            Serial.println("MCF8316D not found");
            continue;
        }
        const char* why = mcf::faultText(in.gateFault, in.ctrlFault);
        Serial.printf("addr 0x%02X  %-11s cmd %3.0f%%  faults %08lX %08lX %s\n", d.mcf.address(), mcf::stateText(in.state),
                      d.speed * 100.0f, (unsigned long)in.gateFault, (unsigned long)in.ctrlFault, why);
    }
}

Mcf8316* chip(Esp32Hal& hal, const char* arg) {
    const int i = driveIndex(arg);
    if (i < 0) {
        Serial.println("which drive? p, a or b");
        return nullptr;
    }
    Mcf8316& c = hal.driveBlock(i).mcf;
    if (!c.present()) {
        Serial.println("that drive's MCF8316D is not responding");
        return nullptr;
    }
    return &c;
}

void run(Esp32Hal& hal, char* cmd) {
    char* argv[5] = {};
    int argc = 0;
    for (char* t = strtok(cmd, " \t"); t && argc < 5; t = strtok(nullptr, " \t")) argv[argc++] = t;
    if (!argc) return;
    const String c = argv[0];
    if (c == "help" || c == "?") {
        help();
    } else if (c == "status") {
        status(hal);
    } else if (c == "profile") {
        for (int i = 0; i < 3; ++i) {
            int bad = -1;
            Serial.printf("%-16s ", kNames[i]);
            if (!hal.driveBlock(i).mcf.present()) Serial.println("not found");
            else if (hal.profileOk(i, bad)) Serial.println("profile OK");
            else Serial.printf("NOT applied: 0x%02X %s\n", mcf::kProfile[bad].reg, mcf::kProfile[bad].what);
        }
    } else if (c == "clear") {
        hal.clearDriveFaults();
        Serial.println("faults cleared");
    } else if (c == "scan") {
        for (int i = 0; i < 3; ++i) {
            Mcf8316& m = hal.driveBlock(i).mcf;
            Serial.printf("%-16s %s\n", kNames[i], m.find() ? "found" : "not found");
            hal.driveBlock(i).configured = false;
        }
    } else if (Mcf8316* m = chip(hal, argv[1])) {
        const int i = driveIndex(argv[1]);
        if (c == "rd" && argc >= 3) {
            uint32_t v;
            const uint16_t reg = static_cast<uint16_t>(strtoul(argv[2], nullptr, 16));
            if (m->read32(reg, v)) Serial.printf("0x%03X = 0x%08lX\n", reg, (unsigned long)v);
            else Serial.println("read failed");
        } else if (c == "wr" && argc >= 4) {
            const uint16_t reg = static_cast<uint16_t>(strtoul(argv[2], nullptr, 16));
            const uint32_t v = strtoul(argv[3], nullptr, 16);
            Serial.println(m->write32(reg, v) ? "ok" : "write failed");
        } else if (c == "dump") {
            for (uint16_t r = mcf::SHADOW_FIRST; r <= mcf::SHADOW_LAST; r += 2) {
                uint32_t v;
                if (m->read32(r, v)) Serial.printf("0x%03X = 0x%08lX\n", r, (unsigned long)v);
                else Serial.printf("0x%03X   read failed\n", r);
            }
        } else if (c == "load") {
            const bool ok = m->write32(mcf::ALGO_CTRL1, mcf::CMD_EEPROM_READ);
            delay(100);
            hal.driveBlock(i).configured = false;   // the EEPROM copy may have a different speed mode
            Serial.println(ok ? "EEPROM loaded into the shadow registers" : "failed");
        } else if (c == "save") {
            if (hal.driveBlock(i).speed > 0) {
                Serial.println("stop the motor first (set its speed to 0 % or use feed mode)");
            } else {
                hal.driveConfigure(i);   // the saved copy then starts with the profile (and PWM speed input)
                const bool ok = m->write32(mcf::ALGO_CTRL1, mcf::CMD_EEPROM_WRITE);
                delay(300);
                Serial.println(ok ? "shadow registers written to EEPROM" : "failed");
            }
        } else if (c == "maxspeed" && argc >= 4) {
            const float rpm = atof(argv[2]);
            const int pp = atoi(argv[3]);
            const uint32_t field = static_cast<uint32_t>(rpm / 60.0f * pp * 6.0f + 0.5f);   // electrical Hz x 6
            uint32_t cl4;
            if (pp < 1 || field == 0 || field > 0x3FFF || !m->read32(mcf::CLOSED_LOOP4, cl4)) {
                Serial.println("bad value or read failed");
            } else {
                Serial.println(m->write32(mcf::CLOSED_LOOP4, (cl4 & ~0x3FFFul) | field) ? "ok" : "write failed");
            }
        } else if (c == "mpet") {
            const uint32_t cmd = mcf::MPET_CMD | mcf::MPET_R | mcf::MPET_L | mcf::MPET_KE | mcf::MPET_MECH |
                                 mcf::MPET_WRITE_SHADOW;
            Serial.println(m->write32(mcf::ALGO_DEBUG2, cmd)
                               ? "MPET started: watch 'status' for MPET done, then 'params' and 'save'"
                               : "failed");
        } else if (c == "params") {
            uint32_t v;
            if (m->read32(mcf::MTR_PARAMS, v))
                Serial.printf("MOTOR_R %lu  MOTOR_BEMF_CONST %lu  MOTOR_L %lu (table codes, see datasheet 6-2..6-4)\n",
                              (unsigned long)(v >> 24), (unsigned long)((v >> 16) & 0xFF), (unsigned long)((v >> 8) & 0xFF));
            else Serial.println("read failed");
        } else {
            Serial.println("unknown command or missing argument: type help");
        }
    }
}

}  // namespace

void consolePoll(Esp32Hal& hal) {
    while (Serial.available()) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r' || ch == '\n') {
            if (len) {
                line[len] = 0;
                Serial.printf("> %s\n", line);
                run(hal, line);
                len = 0;
            }
        } else if (len < sizeof line - 1) {
            line[len++] = ch;
        }
    }
}
