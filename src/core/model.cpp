#include "dls/model.hpp"

namespace dls {

std::string chip_type_name(ChipType type) {
    switch (type) {
        case ChipType::Custom: return "Custom";
        case ChipType::Nand: return "NAND";
        case ChipType::TriStateBuffer: return "3-STATE BUFFER";
        case ChipType::Clock: return "CLOCK";
        case ChipType::Pulse: return "PULSE";
        case ChipType::Capacitor: return "CAPACITOR";
        case ChipType::DevRam8Bit: return "RAM-8";
        case ChipType::Rom256x16: return "ROM 256×16";
        case ChipType::SevenSegmentDisplay: return "7-SEGMENT";
        case ChipType::DisplayRGB: return "RGB DISPLAY";
        case ChipType::DisplayDot: return "DOT DISPLAY";
        case ChipType::DisplayLED: return "LED";
        case ChipType::Merge1To4Bit: return "1-4BIT";
        case ChipType::Merge1To8Bit: return "1-8BIT";
        case ChipType::Merge4To8Bit: return "4-8BIT";
        case ChipType::Split4To1Bit: return "4-1BIT";
        case ChipType::Split8To4Bit: return "8-4BIT";
        case ChipType::Split8To1Bit: return "8-1BIT";
        case ChipType::In1Bit: return "IN-1";
        case ChipType::In4Bit: return "IN-4";
        case ChipType::In8Bit: return "IN-8";
        case ChipType::Out1Bit: return "OUT-1";
        case ChipType::Out4Bit: return "OUT-4";
        case ChipType::Out8Bit: return "OUT-8";
        case ChipType::Key: return "KEY";
        case ChipType::Bus1Bit: return "BUS-1";
        case ChipType::BusTerminus1Bit: return "BUS TERMINUS-1";
        case ChipType::Bus4Bit: return "BUS-4";
        case ChipType::BusTerminus4Bit: return "BUS TERMINUS-4";
        case ChipType::Bus8Bit: return "BUS-8";
        case ChipType::BusTerminus8Bit: return "BUS TERMINUS-8";
        case ChipType::Buzzer: return "BUZZER";
    }
    return "Unknown";
}


} // namespace dls
