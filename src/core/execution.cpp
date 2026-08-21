#include "dls/execution.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cstdio>
#include <stdexcept>
#include <unordered_map>

namespace dls {
namespace {

std::string trim(std::string_view text) {
    std::size_t first = 0;
    while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) ++first;
    std::size_t last = text.size();
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) --last;
    return std::string{text.substr(first, last - first)};
}

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

std::vector<std::string> split_lines(std::string_view source) {
    std::vector<std::string> lines;
    std::size_t begin = 0;
    while (begin <= source.size()) {
        const auto end = source.find('\n', begin);
        lines.emplace_back(end == std::string_view::npos ? source.substr(begin) : source.substr(begin, end - begin));
        if (end == std::string_view::npos) break;
        begin = end + 1;
    }
    return lines;
}

std::uint8_t parse_byte(std::string_view text, const std::unordered_map<std::string, std::uint8_t>& symbols) {
    const auto key = upper(trim(text));
    if (const auto it = symbols.find(key); it != symbols.end()) return it->second;
    if (key.empty()) return 0;
    int base = 10;
    std::string_view digits = key;
    bool negative = false;
    if (!digits.empty() && digits.front() == '-') { negative = true; digits.remove_prefix(1); }
    if (digits.size() > 2 && digits[0] == '0' && digits[1] == 'X') { base = 16; digits.remove_prefix(2); }
    unsigned value{};
    const auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), value, base);
    if (ec != std::errc{} || ptr != digits.data() + digits.size()) throw std::runtime_error("invalid 8-bit operand: " + key);
    if (negative) {
        if (value > 128) throw std::runtime_error("operand below -128: " + key);
        return static_cast<std::uint8_t>(-static_cast<int>(value));
    }
    if (value > 255) throw std::runtime_error("operand above 255: " + key);
    return static_cast<std::uint8_t>(value);
}

std::string canonical_mnemonic(std::string_view text) {
    auto m = upper(std::string{text});
    std::replace(m.begin(), m.end(), '-', '_');
    return m;
}

OpCode opcode_for(std::string_view mnemonic) {
    const auto m = canonical_mnemonic(mnemonic);
    static const std::unordered_map<std::string, OpCode> table{
        {"ADD",OpCode::Add},{"ADD_CONST",OpCode::AddConst},{"ADDI",OpCode::AddConst},
        {"SUBTRACT",OpCode::Subtract},{"SUB",OpCode::Subtract},{"SUBTRACT_CONST",OpCode::SubtractConst},{"SUBI",OpCode::SubtractConst},
        {"COMPARE",OpCode::Compare},{"CMP",OpCode::Compare},{"COMPARE_CONST",OpCode::CompareConst},{"CMPI",OpCode::CompareConst},
        {"LEFT_SHIFT",OpCode::LeftShift},{"SHL",OpCode::LeftShift},
        {"BITWISE_AND",OpCode::BitwiseAnd},{"AND",OpCode::BitwiseAnd},{"BITWISE_AND_CONST",OpCode::BitwiseAndConst},{"ANDI",OpCode::BitwiseAndConst},
        {"BITWISE_OR",OpCode::BitwiseOr},{"OR",OpCode::BitwiseOr},{"BITWISE_OR_CONST",OpCode::BitwiseOrConst},{"ORI",OpCode::BitwiseOrConst},
        {"JUMP",OpCode::Jump},{"JMP",OpCode::Jump},{"JUMP_IF_ZERO",OpCode::JumpIfZero},{"JZ",OpCode::JumpIfZero},
        {"JUMP_IF_NOT_ZERO",OpCode::JumpIfNotZero},{"JNZ",OpCode::JumpIfNotZero},
        {"A_REG_SET_CONSTANT",OpCode::ARegSetConstant},{"LDI_A",OpCode::ARegSetConstant},{"LDI",OpCode::ARegSetConstant},
        {"RAM_TO_A",OpCode::RamToA},{"RAM>A",OpCode::RamToA},{"LD_A",OpCode::RamToA},{"B_TO_A",OpCode::BToA},{"B>A",OpCode::BToA},{"MOV_B_A",OpCode::BToA},
        {"CONST_TO_B",OpCode::ConstToB},{"LDI_B",OpCode::ConstToB},{"RAM_TO_B",OpCode::RamToB},{"RAM>B",OpCode::RamToB},{"LD_B",OpCode::RamToB},
        {"A_TO_B",OpCode::AToB},{"A>B",OpCode::AToB},{"MOV_A_B",OpCode::AToB},{"A_TO_RAM_ADDRESS",OpCode::AToRamAddress},{"A>MAR",OpCode::AToRamAddress},{"MAR_A",OpCode::AToRamAddress},
        {"CONST_TO_RAM_ADDRESS",OpCode::ConstToRamAddress},{"MAR_I",OpCode::ConstToRamAddress},
        {"CONST_TO_RAM",OpCode::ConstToRam},{"ST_I",OpCode::ConstToRam},{"A_TO_RAM",OpCode::AToRam},{"A>RAM",OpCode::AToRam},{"ST_A",OpCode::AToRam},
        {"B_TO_RAM",OpCode::BToRam},{"B>RAM",OpCode::BToRam},{"ST_B",OpCode::BToRam},{"A_TO_DISPLAY_REG",OpCode::AToDisplayReg},{"A>DISP",OpCode::AToDisplayReg},{"DISP_A",OpCode::AToDisplayReg},
        {"B_TO_DISPLAY_REG",OpCode::BToDisplayReg},{"B>DISP",OpCode::BToDisplayReg},{"DISP_B",OpCode::BToDisplayReg},{"DISPLAY_WRITE",OpCode::DisplayWrite},{"PIXEL",OpCode::DisplayWrite},
        {"HALT",OpCode::Halt},
    };
    if (const auto it = table.find(m); it != table.end()) return it->second;
    throw std::runtime_error("unknown mnemonic: " + m);
}

bool opcode_takes_operand(OpCode op) noexcept {
    switch(op) {
        case OpCode::AddConst:
        case OpCode::SubtractConst:
        case OpCode::CompareConst:
        case OpCode::BitwiseAndConst:
        case OpCode::BitwiseOrConst:
        case OpCode::Jump:
        case OpCode::JumpIfZero:
        case OpCode::JumpIfNotZero:
        case OpCode::ARegSetConstant:
        case OpCode::ConstToB:
        case OpCode::ConstToRamAddress:
        case OpCode::ConstToRam:
            return true;
        default:
            return false;
    }
}


std::string canonical_probe_role(std::string role) {
    role=upper(std::move(role));
    static const std::unordered_map<std::string,std::string> semantic_aliases{
        {"FRONTEND.PC","PC"}, {"FRONTEND.NEXT_PC","NEXT PC"}, {"FRONTEND.FETCH","FETCH 2-WIDE"},
        {"FRONTEND.IR","IR"}, {"DECODE.OPCODE","DECODE"},
        {"STATE.A","ACC"}, {"STATE.REGISTER_FILE","REG FILE"},
        {"BRANCH.PREDICTOR","PREDICTOR"}, {"BRANCH.TARGET","TARGET"},
        {"BRANCH.MISPREDICT","MISPREDICT"}, {"BRANCH.UNIT","BRANCH UNIT"},
        {"RENAME.MAP","RENAME MAP"}, {"RENAME.FREE_LIST","FREE LIST"},
        {"RENAME.PRF","PHYS REG FILE"}, {"RENAME.BUSY","BUSY TABLE"},
        {"RENAME.SOURCE_TAGS","SOURCE TAGS"},
        {"ISSUE.IN_ORDER","IN-ORDER ISSUE"}, {"ISSUE.QUEUE","ISSUE QUEUE"},
        {"ISSUE.WAKEUP","WAKEUP"}, {"ISSUE.SELECT","SELECT"},
        {"MEMORY.LSU","LSU"}, {"MEMORY.LSQ","LSQ"},
        {"RETIRE.ROB","ROB"}, {"RETIRE.COMMIT","COMMIT"}, {"RETIRE.ARCH_STATE","ARCH STATE"},
        {"UOP.QUEUE","UOP QUEUE"}, {"UOP.DECODE","DECODE"}, {"UOP.SEQUENCER","SEQUENCER"},
        {"FORWARD.BYPASS","BYPASS"},
        {"PIPELINE.IF_ID","IF/ID"}, {"PIPELINE.ID_EX","ID/EX"},
        {"PIPELINE.EX_MEM","EX/MEM"}, {"PIPELINE.MEM_WB","MEM/WB"},
        {"EXECUTE.ALU0","ALU"}, {"EXECUTE.ALU1","ALU"},
    };
    if(const auto it=semantic_aliases.find(role);it!=semantic_aliases.end()) return it->second;
    return role;
}

std::string_view short_name(OpCode op) {
    switch (op) {
        case OpCode::Add:return "ADD"; case OpCode::AddConst:return "ADDI";
        case OpCode::Subtract:return "SUB"; case OpCode::SubtractConst:return "SUBI";
        case OpCode::Compare:return "CMP"; case OpCode::CompareConst:return "CMPI";
        case OpCode::LeftShift:return "SHL"; case OpCode::BitwiseAnd:return "AND";
        case OpCode::BitwiseAndConst:return "ANDI"; case OpCode::BitwiseOr:return "OR";
        case OpCode::BitwiseOrConst:return "ORI"; case OpCode::Jump:return "JMP";
        case OpCode::JumpIfZero:return "JZ"; case OpCode::JumpIfNotZero:return "JNZ";
        case OpCode::ARegSetConstant:return "LDI A"; case OpCode::RamToA:return "RAM>A";
        case OpCode::BToA:return "B>A"; case OpCode::ConstToB:return "LDI B";
        case OpCode::RamToB:return "RAM>B"; case OpCode::AToB:return "A>B";
        case OpCode::AToRamAddress:return "A>MAR"; case OpCode::ConstToRamAddress:return "LDI MAR";
        case OpCode::ConstToRam:return "I>RAM"; case OpCode::AToRam:return "A>RAM";
        case OpCode::BToRam:return "B>RAM"; case OpCode::AToDisplayReg:return "A>DISP";
        case OpCode::BToDisplayReg:return "B>DISP"; case OpCode::DisplayWrite:return "PIXEL";
        case OpCode::Halt:return "HALT";
    }
    return "?";
}

OpCode decode_op(std::uint16_t encoding) { return static_cast<OpCode>((encoding >> 8U) & 0xffU); }
std::uint8_t decode_arg(std::uint16_t encoding) { return static_cast<std::uint8_t>(encoding & 0xffU); }

bool is_alu(OpCode op) { return static_cast<unsigned>(op) <= static_cast<unsigned>(OpCode::BitwiseOrConst); }
bool writes_a(OpCode op) {
    switch(op){
        case OpCode::Add: case OpCode::AddConst: case OpCode::Subtract: case OpCode::SubtractConst:
        case OpCode::LeftShift: case OpCode::BitwiseAnd: case OpCode::BitwiseAndConst:
        case OpCode::BitwiseOr: case OpCode::BitwiseOrConst: case OpCode::ARegSetConstant:
        case OpCode::RamToA: case OpCode::BToA: return true;
        default:return false;
    }
}
bool writes_b(OpCode op) { return op==OpCode::ConstToB || op==OpCode::RamToB || op==OpCode::AToB; }
bool reads_a(OpCode op) {
    switch(op){
        case OpCode::Add: case OpCode::AddConst: case OpCode::Subtract: case OpCode::SubtractConst:
        case OpCode::Compare: case OpCode::CompareConst: case OpCode::LeftShift: case OpCode::BitwiseAnd:
        case OpCode::BitwiseAndConst: case OpCode::BitwiseOr: case OpCode::BitwiseOrConst:
        case OpCode::AToB: case OpCode::AToRamAddress: case OpCode::AToRam: case OpCode::AToDisplayReg:
        case OpCode::DisplayWrite:return true;
        default:return false;
    }
}
bool reads_b(OpCode op) {
    switch(op){
        case OpCode::Add: case OpCode::Subtract: case OpCode::Compare: case OpCode::BitwiseAnd: case OpCode::BitwiseOr:
        case OpCode::BToA: case OpCode::BToRam: case OpCode::BToDisplayReg: case OpCode::DisplayWrite:return true;
        default:return false;
    }
}
bool writes_mar(OpCode op) { return op==OpCode::AToRamAddress || op==OpCode::ConstToRamAddress; }
bool reads_mar(OpCode op) { return op==OpCode::RamToA || op==OpCode::RamToB || op==OpCode::ConstToRam || op==OpCode::AToRam || op==OpCode::BToRam; }
bool writes_flags(OpCode op) { return is_alu(op); }
bool reads_flags(OpCode op) { return op==OpCode::JumpIfZero || op==OpCode::JumpIfNotZero; }
bool is_load(OpCode op) { return op==OpCode::RamToA || op==OpCode::RamToB; }
bool is_store(OpCode op) {
    return op==OpCode::ConstToRam || op==OpCode::AToRam || op==OpCode::BToRam;
}
bool is_data_memory(OpCode op) { return is_load(op) || is_store(op); }
bool is_branch(OpCode op) { return op==OpCode::Jump || op==OpCode::JumpIfZero || op==OpCode::JumpIfNotZero; }

constexpr std::uint8_t reg_a_mask       = 1U << 0U;
constexpr std::uint8_t reg_b_mask       = 1U << 1U;
constexpr std::uint8_t reg_mar_mask     = 1U << 2U;
constexpr std::uint8_t reg_flags_mask   = 1U << 3U;
constexpr std::uint8_t reg_display_mask = 1U << 4U;

bool reads_display(OpCode op) { return op==OpCode::DisplayWrite; }
bool writes_display(OpCode op) { return op==OpCode::AToDisplayReg || op==OpCode::BToDisplayReg; }

std::uint8_t read_mask_for(OpCode op) {
    std::uint8_t mask{};
    if(reads_a(op)) mask |= reg_a_mask;
    if(reads_b(op)) mask |= reg_b_mask;
    if(reads_mar(op)) mask |= reg_mar_mask;
    if(reads_flags(op)) mask |= reg_flags_mask;
    if(reads_display(op)) mask |= reg_display_mask;
    return mask;
}

std::uint8_t write_mask_for(OpCode op) {
    std::uint8_t mask{};
    if(writes_a(op)) mask |= reg_a_mask;
    if(writes_b(op)) mask |= reg_b_mask;
    if(writes_mar(op)) mask |= reg_mar_mask;
    if(writes_flags(op)) mask |= reg_flags_mask;
    if(writes_display(op)) mask |= reg_display_mask;
    return mask;
}

int uop_count_for(OpCode op) {
    switch(op) {
        case OpCode::RamToA: case OpCode::RamToB:
        case OpCode::ConstToRam: case OpCode::AToRam: case OpCode::BToRam:
        case OpCode::DisplayWrite:
            return 2; // address/index generation + memory/display operation
        default:
            return 1;
    }
}

std::string uop_name(OpCode op, int index, int count) {
    if(count==1) {
        if(is_branch(op)) return "BR";
        if(op==OpCode::Halt) return "HALT";
        return "ALU";
    }
    if(index==0) return op==OpCode::DisplayWrite ? "PIXEL-ADDR" : "AGU";
    if(op==OpCode::RamToA || op==OpCode::RamToB) return "LOAD";
    if(op==OpCode::DisplayWrite) return "PIXEL-WRITE";
    return "STORE";
}

std::uint8_t pack_flags(bool zero, bool negative, bool carry) {
    return static_cast<std::uint8_t>((zero?1U:0U) | (negative?2U:0U) | (carry?4U:0U));
}

template <class TokenLike>
std::string token_text(const TokenLike& token) {
    char address[8]{}; std::snprintf(address,sizeof(address),"%02X",token.address);
    return "I" + std::to_string(token.serial) + " @" + address + " " + disassemble_instruction(token.encoding);
}

struct Builder {
    ProgramImage image;
    std::vector<ProgramLine> lines;
    std::uint16_t pc{};
    Builder() { image.code.fill(encode_instruction(OpCode::Halt)); }
    void emit(OpCode op, int operand=0, std::string comment={}) {
        if (pc>=256) throw std::runtime_error("original program exceeds instruction memory");
        const auto arg=static_cast<std::uint8_t>(operand);
        const auto word=encode_instruction(op,arg);
        image.code[pc]=word;
        std::string src{short_name(op)};
        if (op!=OpCode::Halt && op!=OpCode::RamToA && op!=OpCode::BToA && op!=OpCode::RamToB && op!=OpCode::AToB &&
            op!=OpCode::AToRamAddress && op!=OpCode::AToRam && op!=OpCode::BToRam && op!=OpCode::AToDisplayReg &&
            op!=OpCode::BToDisplayReg && op!=OpCode::DisplayWrite && op!=OpCode::Add && op!=OpCode::Subtract &&
            op!=OpCode::Compare && op!=OpCode::LeftShift && op!=OpCode::BitwiseAnd && op!=OpCode::BitwiseOr) src += " " + std::to_string(operand);
        if (!comment.empty()) src += " ; " + comment;
        lines.push_back({static_cast<std::uint8_t>(pc),word,std::move(src),disassemble_instruction(word)});
        ++pc;
    }
    ProgramImage finish(){ image.listing=std::move(lines); image.size=pc; return image; }
};

} // namespace

std::string_view architecture_name(ArchitectureKind kind) noexcept {
    switch (kind) {
        case ArchitectureKind::LiteralFde:return "01 LITERAL F/D/E"; case ArchitectureKind::Multicycle:return "02 MULTICYCLE";
        case ArchitectureKind::HardwiredControl:return "03 HARDWIRED CONTROL"; case ArchitectureKind::Microcoded:return "04 MICROCODED";
        case ArchitectureKind::InstructionCache:return "05 SRAM INSTRUCTION CACHE"; case ArchitectureKind::Pipeline3:return "06 3-STAGE PIPELINE";
        case ArchitectureKind::Pipeline5:return "07 NAIVE 5-STAGE (HAZARDS)"; case ArchitectureKind::HazardDetection:return "08 HAZARD DETECTION";
        case ArchitectureKind::Forwarding:return "09 FORWARDING"; case ArchitectureKind::BranchPrediction:return "10 BRANCH PREDICTION";
        case ArchitectureKind::Superscalar2:return "11 2-WIDE SUPERSCALAR"; case ArchitectureKind::MicroOps:return "12 MICRO-OPS";
        case ArchitectureKind::RegisterRenaming:return "13 REGISTER RENAMING"; case ArchitectureKind::OutOfOrder:return "14 OUT-OF-ORDER ISSUE";
        case ArchitectureKind::MultipleExecutionUnits:return "15 MULTIPLE EXECUTION UNITS"; case ArchitectureKind::ReorderBuffer:return "16 PRECISE ROB RETIREMENT";
    }
    return "CPU";
}

std::optional<ArchitectureKind> architecture_from_chip_name(std::string_view name) noexcept {
    if (!(name.starts_with("BOARD-") || name.starts_with("CPU-"))) return std::nullopt;
    const auto start=name.starts_with("BOARD-")?6U:4U;
    if(start+2>name.size())return std::nullopt;
    unsigned number{}; const auto [ptr,ec]=std::from_chars(name.data()+start,name.data()+start+2,number);
    if(ec!=std::errc{}||ptr!=name.data()+start+2||number<1||number>16)return std::nullopt;
    return static_cast<ArchitectureKind>(number);
}

std::string disassemble_instruction(std::uint16_t encoding) {
    const auto raw=(encoding>>8U)&0xffU;
    if(raw>static_cast<unsigned>(OpCode::Halt)){
        char buf[24]{};std::snprintf(buf,sizeof(buf),"DATA %04X",encoding);return buf;
    }
    const auto op=static_cast<OpCode>(raw); const auto arg=decode_arg(encoding);
    switch(op){
        case OpCode::Add: case OpCode::Subtract: case OpCode::Compare: case OpCode::LeftShift: case OpCode::BitwiseAnd:
        case OpCode::BitwiseOr: case OpCode::RamToA: case OpCode::BToA: case OpCode::RamToB: case OpCode::AToB:
        case OpCode::AToRamAddress: case OpCode::AToRam: case OpCode::BToRam: case OpCode::AToDisplayReg:
        case OpCode::BToDisplayReg: case OpCode::DisplayWrite: case OpCode::Halt:return std::string{short_name(op)};
        default:return std::string{short_name(op)}+" "+std::to_string(arg);
    }
}

ProgramImage assemble_program(std::string_view source) {
    struct SourceInstruction{std::string source,mnemonic,operand;std::uint16_t address{};};
    ProgramImage image; image.code.fill(encode_instruction(OpCode::Halt));
    std::unordered_map<std::string,std::uint8_t> symbols; std::vector<SourceInstruction> instructions;
    struct DataDirective{std::string name,address,value;};std::vector<DataDirective> data;
    std::uint16_t pc{};
    for(std::string line:split_lines(source)){
        if(const auto semicolon=line.find(';');semicolon!=std::string::npos)line.resize(semicolon);
        line=trim(line);if(line.empty())continue;
        if(const auto colon=line.find(':');colon!=std::string::npos){
            const auto label=upper(trim(std::string_view{line}.substr(0,colon)));if(label.empty())throw std::runtime_error("empty label");
            if(pc>255)throw std::runtime_error("label outside 8-bit program space");
            if(symbols.contains(label)) throw std::runtime_error("duplicate symbol: "+label);
            symbols.emplace(label,static_cast<std::uint8_t>(pc));
            line=trim(std::string_view{line}.substr(colon+1));if(line.empty())continue;
        }
        if(line.starts_with(".data")||line.starts_with(".DATA")){
            std::string rest=trim(std::string_view{line}.substr(5));std::vector<std::string> parts;
            while(!rest.empty()){const auto p=rest.find_first_of(" \t,");if(p==std::string::npos){parts.push_back(rest);break;}if(p)parts.push_back(rest.substr(0,p));rest=trim(std::string_view{rest}.substr(p+1));}
            if(parts.size()!=3)throw std::runtime_error(".data syntax: .data NAME ADDRESS VALUE");
            const auto name=upper(parts[0]);
            if(name.empty()) throw std::runtime_error(".data requires a non-empty symbol name");
            if(symbols.contains(name) || std::any_of(data.begin(),data.end(),[&](const auto& existing){return existing.name==name;}))
                throw std::runtime_error("duplicate symbol: "+name);
            data.push_back({name,parts[1],parts[2]});continue;
        }
        const auto space=line.find_first_of(" \t");const auto mnemonic=upper(space==std::string::npos?line:line.substr(0,space));
        const auto operand=space==std::string::npos?std::string{}:trim(std::string_view{line}.substr(space+1));
        if (pc >= 256) throw std::runtime_error("program exceeds 256 instruction words");
        instructions.push_back({line, mnemonic, operand, pc++});
    }
    for(const auto& d:data){const auto address=parse_byte(d.address,symbols);symbols.emplace(d.name,address);}
    for(const auto& d:data){image.data[parse_byte(d.address,symbols)]=parse_byte(d.value,symbols);}
    for(const auto& in:instructions){
        const auto op=opcode_for(in.mnemonic);
        const bool takes_operand=opcode_takes_operand(op);
        if(takes_operand && trim(in.operand).empty()) throw std::runtime_error("missing operand for "+in.mnemonic);
        if(!takes_operand && !trim(in.operand).empty()) throw std::runtime_error("unexpected operand for "+in.mnemonic+": "+in.operand);
        const auto arg=takes_operand?parse_byte(in.operand,symbols):std::uint8_t{};
        const auto word=encode_instruction(op,arg);image.code[in.address]=word;image.listing.push_back({static_cast<std::uint8_t>(in.address),word,in.source,disassemble_instruction(word)});
    }
    image.size=pc;return image;
}

ProgramImage default_demo_program() {
    Builder b;

    // Microarchitecture tour. This short counted loop deliberately creates the
    // phenomena introduced by the CPU sequence before falling through into the
    // original cellular-automaton workload: a load-use dependency, forwarding
    // chains, memory traffic, consecutive A destinations for renaming, useful
    // 2-wide independent work, and a mostly-taken conditional loop branch.
    constexpr int tour_counter=240, tour_result=242;
    b.emit(OpCode::ConstToRamAddress,tour_counter); b.emit(OpCode::ConstToRam,0,"tour counter = 0");
    const auto tour_loop=static_cast<std::uint8_t>(b.pc);
    b.emit(OpCode::ConstToRamAddress,tour_counter,"MAR and following B immediate are independent");
    b.emit(OpCode::ConstToB,0x55,"independent work for a second issue lane");
    b.emit(OpCode::RamToA,0,"load counter");
    b.emit(OpCode::AddConst,1,"immediate load-use RAW hazard");
    b.emit(OpCode::AToRam,0,"store updated counter");
    b.emit(OpCode::BitwiseAnd,0,"RAW on A/B; forwarding candidate");
    b.emit(OpCode::BitwiseOrConst,0x80,"dependent ALU chain");
    b.emit(OpCode::AToB,0,"B receives transformed value");
    b.emit(OpCode::ARegSetConstant,0x12,"first A destination");
    b.emit(OpCode::ARegSetConstant,0x34,"second A destination: rename removes WAW naming");
    b.emit(OpCode::Add,0,"consume newest A and B");
    b.emit(OpCode::ConstToRamAddress,tour_result); b.emit(OpCode::AToRam,0,"memory-side result");
    b.emit(OpCode::ConstToRamAddress,tour_counter); b.emit(OpCode::RamToA); b.emit(OpCode::CompareConst,8,"loop exits once");
    b.emit(OpCode::JumpIfNotZero,tour_loop,"mostly taken: trains the 2-bit branch predictor");

    constexpr int width=16, rule=32, addr_x=40, addr_y=41;
    constexpr std::string_view seed="1110011000111110";
    for(int i=0;i<width;++i){b.emit(OpCode::ConstToRamAddress,i);b.emit(OpCode::ConstToRam,seed[static_cast<std::size_t>(i)]=='1'?1:0,"initial CA state");}
    constexpr int rule_values[8]{0,0,0,1,1,1,1,0};
    for(int i=0;i<8;++i){b.emit(OpCode::ConstToRamAddress,rule+i);b.emit(OpCode::ConstToRam,rule_values[i],"rule table");}
    b.emit(OpCode::ConstToRamAddress,addr_x);b.emit(OpCode::ConstToRam,0,"x = 0");
    b.emit(OpCode::ConstToRamAddress,addr_y);b.emit(OpCode::ConstToRam,0,"y = 0");
    const auto loop=static_cast<int>(b.pc);
    b.emit(OpCode::ConstToRamAddress,addr_x);b.emit(OpCode::RamToA,0,"A = x");b.emit(OpCode::AToRamAddress);b.emit(OpCode::RamToB,0,"B = state[x]");
    b.emit(OpCode::SubtractConst,1);b.emit(OpCode::BitwiseAndConst,15);b.emit(OpCode::AToRamAddress);b.emit(OpCode::RamToA,0,"A = state[x-1]");
    b.emit(OpCode::LeftShift);b.emit(OpCode::BitwiseOr);b.emit(OpCode::LeftShift);b.emit(OpCode::AToB,0,"B = left/current rule bits");
    b.emit(OpCode::ConstToRamAddress,addr_x);b.emit(OpCode::RamToA);b.emit(OpCode::AddConst,1);b.emit(OpCode::BitwiseAndConst,15);b.emit(OpCode::AToRamAddress);b.emit(OpCode::RamToA,0,"A = state[x+1]");b.emit(OpCode::BitwiseOr,0,"A = rule index");
    b.emit(OpCode::AddConst,rule);b.emit(OpCode::AToRamAddress);b.emit(OpCode::RamToB,0,"B = next cell");
    b.emit(OpCode::ConstToRamAddress,addr_x);b.emit(OpCode::RamToA);b.emit(OpCode::AddConst,width);b.emit(OpCode::AToRamAddress);b.emit(OpCode::BToRam);b.emit(OpCode::BToDisplayReg);
    b.emit(OpCode::ConstToRamAddress,addr_y);b.emit(OpCode::RamToB);b.emit(OpCode::ConstToRamAddress,addr_x);b.emit(OpCode::RamToA,0,"A,B = x,y");b.emit(OpCode::DisplayWrite,0,"draw next cell");
    b.emit(OpCode::AddConst,1,"increment x");b.emit(OpCode::BitwiseAndConst,15);b.emit(OpCode::AToRam);
    const auto jnz_index=b.pc; b.emit(OpCode::JumpIfNotZero,0,"skip row advance");
    b.emit(OpCode::BToA);b.emit(OpCode::AddConst,1,"increment y");b.emit(OpCode::ConstToRamAddress,addr_y);b.emit(OpCode::AToRam);b.emit(OpCode::CompareConst,16);
    const auto jz_index=b.pc;b.emit(OpCode::JumpIfZero,0,"finish after 16 rows");
    for(int i=0;i<width;++i){b.emit(OpCode::ConstToRamAddress,i+width);b.emit(OpCode::RamToA);b.emit(OpCode::ConstToRamAddress,i);b.emit(OpCode::AToRam);}
    const auto continue_addr=static_cast<std::uint8_t>(b.pc);
    b.image.code[jnz_index]=encode_instruction(OpCode::JumpIfNotZero,continue_addr);b.lines[jnz_index].encoding=b.image.code[jnz_index];b.lines[jnz_index].disassembly=disassemble_instruction(b.image.code[jnz_index]);
    b.emit(OpCode::Jump,loop,"next x / next row");
    const auto halt_addr=static_cast<std::uint8_t>(b.pc);
    b.image.code[jz_index]=encode_instruction(OpCode::JumpIfZero,halt_addr);b.lines[jz_index].encoding=b.image.code[jz_index];b.lines[jz_index].disassembly=disassemble_instruction(b.image.code[jz_index]);
    b.emit(OpCode::Halt);
    return b.finish();
}

ProgramImage original_test_program() {
    Builder b;
    b.emit(OpCode::ARegSetConstant,4);b.emit(OpCode::AddConst,10);b.emit(OpCode::AddConst,1);b.emit(OpCode::ConstToB,7);b.emit(OpCode::Subtract);b.emit(OpCode::LeftShift);
    b.emit(OpCode::ConstToB,14);b.emit(OpCode::BitwiseOr);b.emit(OpCode::ConstToB,7);b.emit(OpCode::BitwiseAnd);
    b.emit(OpCode::AToRamAddress);b.emit(OpCode::ConstToRam,64);b.emit(OpCode::ConstToRamAddress,0);b.emit(OpCode::AToRam);b.emit(OpCode::RamToB);b.emit(OpCode::ConstToRamAddress,6);b.emit(OpCode::RamToA);b.emit(OpCode::Add);b.emit(OpCode::ConstToRamAddress,0);b.emit(OpCode::AToRam);
    b.emit(OpCode::ConstToRamAddress,1);b.emit(OpCode::ConstToRam,0);b.emit(OpCode::ConstToRamAddress,2);b.emit(OpCode::ConstToRam,0);b.emit(OpCode::ARegSetConstant,1);b.emit(OpCode::AToDisplayReg);
    const auto loop=static_cast<int>(b.pc);
    b.emit(OpCode::ConstToRamAddress,1);b.emit(OpCode::RamToA);b.emit(OpCode::ConstToRamAddress,2);b.emit(OpCode::RamToB);b.emit(OpCode::DisplayWrite);b.emit(OpCode::ConstToB,1);b.emit(OpCode::Add);b.emit(OpCode::ConstToRamAddress,1);b.emit(OpCode::AToRam);b.emit(OpCode::ConstToRamAddress,2);b.emit(OpCode::RamToA);b.emit(OpCode::Add);b.emit(OpCode::AToRam);b.emit(OpCode::ConstToB,16);b.emit(OpCode::Compare);
    const auto jz=b.pc;b.emit(OpCode::JumpIfZero,0);b.emit(OpCode::Jump,loop);
    const auto after=static_cast<std::uint8_t>(b.pc);b.image.code[jz]=encode_instruction(OpCode::JumpIfZero,after);b.lines[jz].encoding=b.image.code[jz];b.lines[jz].disassembly=disassemble_instruction(b.image.code[jz]);
    b.emit(OpCode::ConstToRamAddress,0);b.emit(OpCode::RamToA);b.emit(OpCode::Halt);
    return b.finish();
}

CpuExecution::CpuExecution(ArchitectureKind architecture, ProgramImage program)
    : architecture_(architecture), program_(std::move(program)) { reset(); }

void CpuExecution::set_program(ProgramImage program) { program_=std::move(program); reset(); }

void CpuExecution::charge_data_memory() noexcept {
    for (std::size_t address=0; address<data_capacitors_.size(); ++address) {
        const auto byte=program_.data[address];
        for (std::size_t bit=0; bit<8; ++bit)
            data_capacitors_[address][bit]=static_cast<std::uint8_t>((byte>>bit)&1U);
    }
}

std::uint8_t CpuExecution::read_data_memory(std::uint8_t address) const noexcept {
    std::uint8_t byte=0;
    for (std::size_t bit=0; bit<8; ++bit)
        byte|=static_cast<std::uint8_t>((data_capacitors_[address][bit]&1U)<<bit);
    return byte;
}

void CpuExecution::write_data_memory(std::uint8_t address, std::uint8_t value) noexcept {
    for (std::size_t bit=0; bit<8; ++bit)
        data_capacitors_[address][bit]=static_cast<std::uint8_t>((value>>bit)&1U);
    state_.data[address]=value;
}

void CpuExecution::reset_physical_registers() {
    rename_map_={0,1,2,3,4};
    committed_map_=rename_map_;
    physical_values_.fill(0);
    physical_ready_.fill(false);
    physical_in_use_.fill(false);
    physical_values_[RegA]=state_.a;
    physical_values_[RegB]=state_.b;
    physical_values_[RegMar]=state_.ram_address;
    physical_values_[RegFlags]=pack_flags(state_.zero,state_.negative,state_.carry);
    physical_values_[RegDisplay]=state_.display_register;
    for(int i=0;i<logical_register_count;++i) {
        physical_ready_[static_cast<std::size_t>(i)]=true;
        physical_in_use_[static_cast<std::size_t>(i)]=true;
    }
}

void CpuExecution::reset() {
    state_={};
    charge_data_memory();
    state_.data=program_.data; // ISA-visible mirror of capacitor charges
    debug_={};
    clock_high_=false;
    cycles_=retired_=next_serial_=0;
    branch_predictions_=branch_mispredictions_=0;
    stalls_=forwarded_operands_=issued_uops_=out_of_order_issues_=renamed_destinations_=load_store_forwards_=memory_wait_cycles_=0;
    instruction_memory_.load(program_.code);
    branch_predictor_.fill(1); // weakly not-taken
    fetch_pc_=0;
    phase_index_=micro_pc_=0;
    current_.reset();
    stages_.clear();
    queue_.clear();
    rob_.clear();
    reset_physical_registers();
    if(architecture_==ArchitectureKind::Pipeline3) stages_.resize(3);
    if(architecture_>=ArchitectureKind::Pipeline5 && architecture_<=ArchitectureKind::BranchPrediction) stages_.resize(5);
    update_debug();
}

void CpuExecution::half_step() { clock_high_=!clock_high_; if(clock_high_) rising_edge(); else update_debug(); }
void CpuExecution::cycle() { if(clock_high_) half_step(); half_step(); half_step(); }
void CpuExecution::instruction() {
    const auto before=retired_;
    int guard=0;
    while(retired_==before && !state_.halted && guard++<16384) cycle();
}

std::optional<CpuExecution::Token> CpuExecution::fetch_token(bool prediction) {
    const auto encoding = architecture_ >= ArchitectureKind::InstructionCache
        ? instruction_memory_.read_cached(fetch_pc_)
        : instruction_memory_.read_dram(fetch_pc_);
    if(!encoding) return std::nullopt;

    Token t;
    t.serial=next_serial_++;
    t.address=fetch_pc_;
    t.encoding=*encoding;
    const auto op=decode_op(t.encoding);
    t.read_mask=read_mask_for(op);
    t.write_mask=write_mask_for(op);
    t.uop_count=architecture_>=ArchitectureKind::MicroOps ? uop_count_for(op) : 1;
    t.uop=uop_name(op,0,t.uop_count);
    const auto arg=decode_arg(t.encoding);
    const auto sequential=static_cast<std::uint8_t>(t.address+1U);
    t.predicted_next=sequential;
    if(prediction && is_branch(op)) {
        ++branch_predictions_;
        if(op==OpCode::Jump) t.predicted_next=arg;
        else if(branch_predictor_[t.address]>=2) t.predicted_next=arg;
    }
    fetch_pc_=t.predicted_next;
    return t;
}

void CpuExecution::latch_architectural_operands(Token& token) const {
    token.operand_a=state_.a;
    token.operand_b=state_.b;
    token.operand_mar=state_.ram_address;
    token.operand_display=state_.display_register;
    token.operand_zero=state_.zero;
    token.operand_negative=state_.negative;
    token.operand_carry=state_.carry;
    token.operands_latched=true;
}

CpuExecution::Effect CpuExecution::evaluate_effect(const Token& token, bool read_memory) const {
    Effect effect;
    const auto op=decode_op(token.encoding);
    const auto arg=decode_arg(token.encoding);
    effect.next_pc=static_cast<std::uint8_t>(token.address+1U);

    auto set_flags=[&](unsigned wide, std::uint8_t result) {
        effect.write_flags=true;
        effect.zero=result==0;
        effect.negative=(result&0x80U)!=0;
        effect.carry=wide>0xffU;
    };
    auto alu=[&](unsigned wide) {
        effect.write_a=true;
        effect.a=static_cast<std::uint8_t>(wide);
        set_flags(wide,effect.a);
    };
    auto compare=[&](unsigned wide) { set_flags(wide,static_cast<std::uint8_t>(wide)); };

    switch(op) {
        case OpCode::Add: alu(static_cast<unsigned>(token.operand_a)+token.operand_b); break;
        case OpCode::AddConst: alu(static_cast<unsigned>(token.operand_a)+arg); break;
        case OpCode::Subtract: alu(static_cast<unsigned>(token.operand_a)-token.operand_b); break;
        case OpCode::SubtractConst: alu(static_cast<unsigned>(token.operand_a)-arg); break;
        case OpCode::Compare: compare(static_cast<unsigned>(token.operand_a)-token.operand_b); break;
        case OpCode::CompareConst: compare(static_cast<unsigned>(token.operand_a)-arg); break;
        case OpCode::LeftShift: alu(static_cast<unsigned>(token.operand_a)<<1U); break;
        case OpCode::BitwiseAnd: alu(token.operand_a&token.operand_b); break;
        case OpCode::BitwiseAndConst: alu(token.operand_a&arg); break;
        case OpCode::BitwiseOr: alu(token.operand_a|token.operand_b); break;
        case OpCode::BitwiseOrConst: alu(token.operand_a|arg); break;
        case OpCode::Jump: effect.next_pc=arg; break;
        case OpCode::JumpIfZero: if(token.operand_zero) effect.next_pc=arg; break;
        case OpCode::JumpIfNotZero: if(!token.operand_zero) effect.next_pc=arg; break;
        case OpCode::ARegSetConstant: effect.write_a=true; effect.a=arg; break;
        case OpCode::RamToA:
            if(read_memory) { effect.write_a=true; effect.a=read_data_memory(token.operand_mar); }
            break;
        case OpCode::BToA: effect.write_a=true; effect.a=token.operand_b; break;
        case OpCode::ConstToB: effect.write_b=true; effect.b=arg; break;
        case OpCode::RamToB:
            if(read_memory) { effect.write_b=true; effect.b=read_data_memory(token.operand_mar); }
            break;
        case OpCode::AToB: effect.write_b=true; effect.b=token.operand_a; break;
        case OpCode::AToRamAddress: effect.write_mar=true; effect.mar=token.operand_a; break;
        case OpCode::ConstToRamAddress: effect.write_mar=true; effect.mar=arg; break;
        case OpCode::ConstToRam:
            effect.write_memory=true; effect.memory_address=token.operand_mar; effect.memory_value=arg; break;
        case OpCode::AToRam:
            effect.write_memory=true; effect.memory_address=token.operand_mar; effect.memory_value=token.operand_a; break;
        case OpCode::BToRam:
            effect.write_memory=true; effect.memory_address=token.operand_mar; effect.memory_value=token.operand_b; break;
        case OpCode::AToDisplayReg:
            effect.write_display_register=true; effect.display_register=token.operand_a; break;
        case OpCode::BToDisplayReg:
            effect.write_display_register=true; effect.display_register=token.operand_b; break;
        case OpCode::DisplayWrite:
            effect.write_pixel=true;
            effect.pixel_x=token.operand_a&15U;
            effect.pixel_y=token.operand_b&15U;
            effect.pixel_value=token.operand_display?1U:0U;
            break;
        case OpCode::Halt: effect.halt=true; effect.next_pc=token.address; break;
    }
    return effect;
}

void CpuExecution::commit_effect(const Token& token) {
    const auto& e=token.effect;
    state_.ir=token.encoding;
    if(e.write_a) state_.a=e.a;
    if(e.write_b) state_.b=e.b;
    if(e.write_mar) state_.ram_address=e.mar;
    if(e.write_flags) { state_.zero=e.zero; state_.negative=e.negative; state_.carry=e.carry; }
    if(e.write_display_register) state_.display_register=e.display_register;
    if(e.write_memory) write_data_memory(e.memory_address,e.memory_value);
    if(e.write_pixel) state_.display[static_cast<std::size_t>(e.pixel_y)*16U+e.pixel_x]=e.pixel_value;
    state_.pc=e.next_pc;
    if(e.halt) state_.halted=true;
    ++retired_;
}

void CpuExecution::resolve_branch(Token& token) {
    const auto op=decode_op(token.encoding);
    if(!is_branch(op) || token.branch_resolved) return;
    token.branch_resolved=true;
    const auto sequential=static_cast<std::uint8_t>(token.address+1U);
    const bool taken=token.effect.next_pc!=sequential;
    if(architecture_>=ArchitectureKind::BranchPrediction) {
        if(op==OpCode::JumpIfZero || op==OpCode::JumpIfNotZero) {
            auto& counter=branch_predictor_[token.address];
            if(taken) counter=static_cast<std::uint8_t>(std::min<int>(3,counter+1));
            else counter=static_cast<std::uint8_t>(std::max<int>(0,counter-1));
        }
        if(token.effect.next_pc!=token.predicted_next) ++branch_mispredictions_;
    }
    token.mispredicted=token.effect.next_pc!=token.predicted_next;
}

bool CpuExecution::is_memory_operation(OpCode op) noexcept { return is_data_memory(op); }

const CpuExecution::Token* CpuExecution::active_data_memory_token() const noexcept {
    auto active=[](const Token& token) {
        return is_data_memory(decode_op(token.encoding)) && !token.done && token.remaining>0;
    };
    if(current_ && active(*current_)) return &*current_;
    for(const auto& slot:stages_) if(slot && active(*slot)) return &*slot;
    for(const auto& token:rob_) if(active(token)) return &token;
    for(const auto& token:queue_) if(active(token)) return &token;
    return nullptr;
}

bool CpuExecution::data_memory_bus_active() const noexcept { return active_data_memory_token()!=nullptr; }

bool CpuExecution::data_memory_bus_write_enable() const noexcept {
    const auto* token=active_data_memory_token();
    return token && is_store(decode_op(token->encoding));
}

std::uint8_t CpuExecution::data_memory_bus_address() const noexcept {
    const auto* token=active_data_memory_token();
    if(!token) return state_.ram_address;
    if(token->memory_address_ready) return token->memory_address;
    return token->operands_latched ? token->operand_mar : state_.ram_address;
}

std::uint8_t CpuExecution::data_memory_bus_write_data() const noexcept {
    const auto* token=active_data_memory_token();
    if(!token) return 0;
    if(token->store_data_ready) return token->store_data;
    switch(decode_op(token->encoding)) {
        case OpCode::ConstToRam: return decode_arg(token->encoding);
        case OpCode::AToRam: return token->operands_latched ? token->operand_a : state_.a;
        case OpCode::BToRam: return token->operands_latched ? token->operand_b : state_.b;
        default: return 0;
    }
}

std::uint8_t CpuExecution::data_memory_bus_read_data() const noexcept {
    return read_data_memory(data_memory_bus_address());
}

bool CpuExecution::memory_port_busy(const std::vector<Token>& tokens, const Token* except) const noexcept {
    for (const auto& token : tokens) {
        if (&token == except || token.done || !token.issued) continue;
        if (is_memory_operation(decode_op(token.encoding)) && token.uop_index + 1 == token.uop_count &&
            !token.memory_bypassed && token.remaining > 0) return true;
    }
    return false;
}

void CpuExecution::advance_sequential(int phases, std::string_view label) {
    if(!current_) {
        auto fetched=fetch_token(false);
        if(!fetched) { debug_.phase=architecture_>=ArchitectureKind::InstructionCache?"I$ REFILL WAIT":"DRAM ROM WAIT"; return; }
        current_=std::move(*fetched);
        phase_index_=0;
    }
    if(phase_index_==0) state_.ir=current_->encoding;
    if(phase_index_==phases-1) {
        const auto op=decode_op(current_->encoding);
        if(is_memory_operation(op)) {
            if(current_->remaining<=0) current_->remaining=capacitor_ram_service_cycles();
            --current_->remaining;
            ++memory_wait_cycles_;
            if(current_->remaining>0) {
                debug_.phase="CAP-RAM "+std::to_string(capacitor_ram_service_cycles()-current_->remaining)+"/"+
                             std::to_string(capacitor_ram_service_cycles());
                return;
            }
        }
        latch_architectural_operands(*current_);
        current_->effect=evaluate_effect(*current_,true);
        current_->effect_ready=true;
        resolve_branch(*current_);
        commit_effect(*current_);
        fetch_pc_=current_->effect.next_pc;
        current_.reset();
        phase_index_=0;
    } else {
        ++phase_index_;
    }
    debug_.phase=std::string(label)+" "+std::to_string(phase_index_+1)+"/"+std::to_string(phases);
}

void CpuExecution::advance_hardwired() {
    if(!current_) {
        auto fetched=fetch_token(false);
        if(!fetched) { debug_.phase=architecture_>=ArchitectureKind::InstructionCache?"I$ REFILL WAIT":"DRAM ROM WAIT"; return; }
        current_=std::move(*fetched);
        phase_index_=0;
    }
    static constexpr std::string_view phases[]{"FETCH-ADDR","FETCH-READ","DECODE","EXECUTE","WRITEBACK"};
    const auto op=decode_op(current_->encoding);
    const std::uint32_t control=(static_cast<std::uint32_t>(op)<<5U)|static_cast<std::uint32_t>(phase_index_&31);
    if(phase_index_==4) {
        if(is_memory_operation(op)) {
            if(current_->remaining<=0) current_->remaining=capacitor_ram_service_cycles();
            --current_->remaining;
            ++memory_wait_cycles_;
            if(current_->remaining>0) {
                debug_.phase="CAP-RAM "+std::to_string(capacitor_ram_service_cycles()-current_->remaining)+"/"+
                             std::to_string(capacitor_ram_service_cycles());
                return;
            }
        }
        latch_architectural_operands(*current_);
        current_->effect=evaluate_effect(*current_,true);
        current_->effect_ready=true;
        resolve_branch(*current_);
        commit_effect(*current_);
        fetch_pc_=current_->effect.next_pc;
        current_.reset();
        phase_index_=0;
    } else ++phase_index_;
    char text[64]{};
    std::snprintf(text,sizeof(text),"PLA %s CW=%03X",phases[std::min(phase_index_,4)].data(),control&0xfffU);
    debug_.phase=text;
}

void CpuExecution::advance_microcoded() {
    if(!current_) {
        auto fetched=fetch_token(false);
        if(!fetched) { debug_.phase=architecture_>=ArchitectureKind::InstructionCache?"I$ REFILL WAIT":"DRAM ROM WAIT"; return; }
        current_=std::move(*fetched);
        micro_pc_=0;
    }
    const auto op=decode_op(current_->encoding);
    const int terminal=is_data_memory(op)||op==OpCode::DisplayWrite?5:4;
    if(micro_pc_>=terminal) {
        if(is_memory_operation(op)) {
            if(current_->remaining<=0) current_->remaining=capacitor_ram_service_cycles();
            --current_->remaining;
            ++memory_wait_cycles_;
            if(current_->remaining>0) {
                debug_.phase="uRAM "+std::to_string(capacitor_ram_service_cycles()-current_->remaining)+"/"+
                             std::to_string(capacitor_ram_service_cycles());
                return;
            }
        }
        latch_architectural_operands(*current_);
        current_->effect=evaluate_effect(*current_,true);
        current_->effect_ready=true;
        resolve_branch(*current_);
        commit_effect(*current_);
        fetch_pc_=current_->effect.next_pc;
        current_.reset();
        micro_pc_=0;
    } else ++micro_pc_;
    debug_.phase="uPC "+std::to_string(micro_pc_)+" / "+std::to_string(terminal);
}

void CpuExecution::flush_pipeline_to(std::uint8_t pc) {
    fetch_pc_=pc;
    instruction_memory_.cancel_request();
    for(auto& s:stages_) s.reset();
}

void CpuExecution::advance_pipeline3() {
    if(stages_.size()!=3) stages_.assign(3,std::nullopt);

    bool redirect=false;
    std::uint8_t redirect_pc{};
    if(stages_[2]) {
        auto& resident=*stages_[2];
        const auto op=decode_op(resident.encoding);
        if(is_memory_operation(op)) {
            if(resident.remaining<=0) resident.remaining=capacitor_ram_service_cycles();
            --resident.remaining;
            ++memory_wait_cycles_;
            if(resident.remaining>0) {
                debug_.phase="3-STAGE CAP-RAM "+std::to_string(capacitor_ram_service_cycles()-resident.remaining)+"/"+
                             std::to_string(capacitor_ram_service_cycles());
                return;
            }
        }
        auto token=resident;
        if(!token.operands_latched) latch_architectural_operands(token);
        token.effect=evaluate_effect(token,true);
        token.effect_ready=true;
        resolve_branch(token);
        redirect=is_branch(decode_op(token.encoding)) && token.mispredicted;
        redirect_pc=token.effect.next_pc;
        commit_effect(token);
        stages_[2].reset();
        if(state_.halted) { stages_[0].reset(); stages_[1].reset(); fetch_pc_=redirect_pc; debug_.phase="HALT"; return; }
    }

    if(redirect) {
        stages_[0].reset(); stages_[1].reset(); fetch_pc_=redirect_pc;
        instruction_memory_.cancel_request();
    }

    if(!stages_[2] && stages_[1]) {
        auto token=std::move(*stages_[1]);
        latch_architectural_operands(token); // EX/WB from the previous instruction happened first this cycle.
        stages_[2]=std::move(token);
        stages_[1].reset();
    }
    if(!stages_[1] && stages_[0]) { stages_[1]=std::move(stages_[0]); stages_[0].reset(); }
    if(!stages_[0] && !state_.halted)
        if(auto fetched=fetch_token(false)) stages_[0]=std::move(*fetched);
    debug_.phase=redirect?"BRANCH FLUSH":"3-STAGE";
}

void CpuExecution::advance_pipeline5(Pipeline5Features features) {
    if(stages_.size()!=5) stages_.assign(5,std::nullopt);

    if(stages_[4]) {
        if(stages_[4]->effect_ready) commit_effect(*stages_[4]);
        stages_[4].reset();
        if(state_.halted) { for(std::size_t i=0;i<4;++i) stages_[i].reset(); debug_.phase="HALT"; return; }
    }

    if(stages_[3]) {
        auto& mem=*stages_[3];
        const auto op=decode_op(mem.encoding);
        if(is_memory_operation(op)) {
            if(mem.remaining<=0) mem.remaining=capacitor_ram_service_cycles();
            --mem.remaining;
            ++memory_wait_cycles_;
            if(mem.remaining>0) {
                debug_.phase="MEM CAP-RAM "+std::to_string(capacitor_ram_service_cycles()-mem.remaining)+"/"+
                             std::to_string(capacitor_ram_service_cycles());
                return; // one primitive single-port memory blocks this in-order pipe
            }
        }
        if(is_load(op)) {
            mem.effect=evaluate_effect(mem,true);
            mem.effect_ready=true;
        }
    }

    bool redirect=false;
    std::uint8_t redirect_pc{};
    if(stages_[2]) {
        auto& ex=*stages_[2];
        if(!ex.operands_latched) latch_architectural_operands(ex);
        ex.effect=evaluate_effect(ex,false);
        if(!is_load(decode_op(ex.encoding))) ex.effect_ready=true;
        resolve_branch(ex);
        if(is_branch(decode_op(ex.encoding)) && ex.mispredicted) {
            redirect=true;
            redirect_pc=ex.effect.next_pc;
            stages_[0].reset();
            stages_[1].reset();
            fetch_pc_=redirect_pc;
            instruction_memory_.cancel_request();
        }
    }

    bool stall=false;
    if(!redirect && stages_[1]) {
        auto& id=*stages_[1];
        const auto reads=id.read_mask;
        if(features.detects_hazards) {
            for(const std::size_t older : {2U,3U}) {
                if(!stages_[older]) continue;
                const auto overlap=static_cast<std::uint8_t>(stages_[older]->write_mask & reads);
                if(overlap==0) continue;
                if(!features.forwards_operands) { stall=true; break; }
                // With forwarding, a producer in EX must already have the requested result.
                const auto& p=*stages_[older];
                auto ready_for=[&](std::uint8_t bit) {
                    if(!(p.write_mask&bit)) return true;
                    if(!p.effect_ready) return false;
                    if(bit==reg_a_mask) return p.effect.write_a;
                    if(bit==reg_b_mask) return p.effect.write_b;
                    if(bit==reg_mar_mask) return p.effect.write_mar;
                    if(bit==reg_flags_mask) return p.effect.write_flags;
                    if(bit==reg_display_mask) return p.effect.write_display_register;
                    return false;
                };
                for(std::uint8_t bit : {reg_a_mask,reg_b_mask,reg_mar_mask,reg_flags_mask,reg_display_mask})
                    if((overlap&bit) && !ready_for(bit)) stall=true;
                if(stall) break;
            }
        }

        if(!stall) {
            latch_architectural_operands(id);
            if(features.forwards_operands) {
                auto apply=[&](const Token& p, std::uint8_t bit) {
                    if(!(p.write_mask&bit) || !p.effect_ready) return false;
                    if(bit==reg_a_mask && p.effect.write_a) id.operand_a=p.effect.a;
                    else if(bit==reg_b_mask && p.effect.write_b) id.operand_b=p.effect.b;
                    else if(bit==reg_mar_mask && p.effect.write_mar) id.operand_mar=p.effect.mar;
                    else if(bit==reg_flags_mask && p.effect.write_flags) { id.operand_zero=p.effect.zero; id.operand_negative=p.effect.negative; id.operand_carry=p.effect.carry; }
                    else if(bit==reg_display_mask && p.effect.write_display_register) id.operand_display=p.effect.display_register;
                    else return false;
                    ++forwarded_operands_;
                    return true;
                };
                // Youngest older producer wins: EX before MEM.
                for(std::uint8_t bit : {reg_a_mask,reg_b_mask,reg_mar_mask,reg_flags_mask,reg_display_mask}) {
                    if(!(reads&bit)) continue;
                    bool matched=false;
                    for(const std::size_t older : {2U,3U}) {
                        if(stages_[older] && (stages_[older]->write_mask&bit)) {
                            matched=apply(*stages_[older],bit);
                            break;
                        }
                    }
                    (void)matched;
                }
            }
        }
    }
    if(stall) ++stalls_;

    if(!stages_[4] && stages_[3]) { stages_[4]=std::move(stages_[3]); stages_[3].reset(); }
    if(!stages_[3] && stages_[2]) { stages_[3]=std::move(stages_[2]); stages_[2].reset(); }
    if(!stall && !redirect && !stages_[2] && stages_[1]) { stages_[2]=std::move(stages_[1]); stages_[1].reset(); }
    if(!redirect && !stages_[1] && stages_[0]) { stages_[1]=std::move(stages_[0]); stages_[0].reset(); }
    if(!stages_[0] && !state_.halted)
        if(auto fetched=fetch_token(features.predicts_branches)) stages_[0]=std::move(*fetched);

    debug_.phase=stall?"STALL":redirect?"BRANCH FLUSH":"5-STAGE";
}

void CpuExecution::advance_superscalar() {
    // Retire in program order, up to two instructions per cycle.
    int retire_budget=2;
    while(!queue_.empty() && queue_.front().done && retire_budget-->0) {
        commit_effect(queue_.front());
        queue_.erase(queue_.begin());
        if(state_.halted) { queue_.clear(); break; }
    }
    if(state_.halted) { debug_.phase="HALTED"; return; }

    std::optional<std::size_t> redirect_index;
    for(std::size_t i=0;i<queue_.size();++i) {
        auto& t=queue_[i];
        if(!t.issued || t.done) continue;
        if(is_memory_operation(decode_op(t.encoding))) ++memory_wait_cycles_;
        if(--t.remaining<=0) {
            t.effect=evaluate_effect(t,true);
            const auto op=decode_op(t.encoding);
            if(op==OpCode::RamToA || op==OpCode::RamToB) {
                for(std::size_t j=i;j-->0;) {
                    const auto& older=queue_[j];
                    if(older.effect_ready && older.effect.write_memory && older.effect.memory_address==t.operand_mar) {
                        if(op==OpCode::RamToA) { t.effect.write_a=true; t.effect.a=older.effect.memory_value; }
                        else { t.effect.write_b=true; t.effect.b=older.effect.memory_value; }
                        break;
                    }
                }
            }
            t.effect_ready=true;
            resolve_branch(t);
            t.done=true;
            if(t.mispredicted && !redirect_index) redirect_index=i;
        }
    }
    if(redirect_index) {
        const auto pc=queue_[*redirect_index].effect.next_pc;
        queue_.erase(queue_.begin()+static_cast<std::ptrdiff_t>(*redirect_index+1),queue_.end());
        fetch_pc_=pc;
        instruction_memory_.cancel_request();
    }

    int issue_budget=2;
    bool prior_waiting=false;
    for(std::size_t i=0;i<queue_.size() && issue_budget>0;++i) {
        auto& t=queue_[i];
        if(t.done || t.issued) continue;
        if(prior_waiting) break; // explicitly in-order superscalar issue.

        bool blocked=false;
        latch_architectural_operands(t);
        const auto op=decode_op(t.encoding);
        if(is_data_memory(op) || op==OpCode::DisplayWrite) {
            for(std::size_t j=0;j<i;++j) {
                const auto older_op=decode_op(queue_[j].encoding);
                if((is_data_memory(older_op) || older_op==OpCode::DisplayWrite) && !queue_[j].effect_ready) { blocked=true; break; }
            }
        }
        for(std::size_t j=0;j<i && !blocked;++j) {
            const auto& older=queue_[j];
            const auto overlap=static_cast<std::uint8_t>(older.write_mask&t.read_mask);
            if(!overlap) continue;
            if(!older.effect_ready) { blocked=true; break; }
            auto forward=[&](std::uint8_t bit) {
                if(bit==reg_a_mask && older.effect.write_a) t.operand_a=older.effect.a;
                else if(bit==reg_b_mask && older.effect.write_b) t.operand_b=older.effect.b;
                else if(bit==reg_mar_mask && older.effect.write_mar) t.operand_mar=older.effect.mar;
                else if(bit==reg_flags_mask && older.effect.write_flags) { t.operand_zero=older.effect.zero; t.operand_negative=older.effect.negative; t.operand_carry=older.effect.carry; }
                else if(bit==reg_display_mask && older.effect.write_display_register) t.operand_display=older.effect.display_register;
            };
            for(std::uint8_t bit : {reg_a_mask,reg_b_mask,reg_mar_mask,reg_flags_mask,reg_display_mask}) if(overlap&bit) forward(bit);
        }
        if(blocked) { prior_waiting=true; ++stalls_; break; }
        t.issued=true;
        t.remaining=is_memory_operation(decode_op(t.encoding))?capacitor_ram_service_cycles():1;
        ++issued_uops_;
        --issue_budget;
    }

    while(queue_.size()<8 && !state_.halted) {
        auto first=fetch_token(true);
        if(!first) break;
        queue_.push_back(std::move(*first));
        if(queue_.size()>=8) break;
        auto second=fetch_token(true);
        if(!second) break;
        queue_.push_back(std::move(*second));
    }
    debug_.phase="2-WIDE IN-ORDER ISSUE";
}

void CpuExecution::advance_microops() {
    // Stage 12 keeps the two-wide in-order front end from stage 11, but the
    // scheduler now sees micro-operations. A macro-instruction may occupy more
    // than one issue opportunity (AGU + LOAD/STORE, PIXEL-ADDR + PIXEL-WRITE).
    int retire_budget=2;
    while(!queue_.empty() && queue_.front().done && retire_budget-->0) {
        commit_effect(queue_.front());
        queue_.erase(queue_.begin());
        if(state_.halted) { queue_.clear(); break; }
    }
    if(state_.halted) { debug_.phase="HALTED"; return; }

    std::optional<std::size_t> redirect_index;
    for(std::size_t i=0;i<queue_.size();++i) {
        auto& t=queue_[i];
        if(!t.issued || t.done) continue;
        if(is_memory_operation(decode_op(t.encoding)) && t.uop_index+1==t.uop_count) ++memory_wait_cycles_;
        if(--t.remaining>0) continue;
        t.issued=false;
        if(t.uop_index+1<t.uop_count) {
            const auto op=decode_op(t.encoding);
            if(t.uop_index==0 && is_data_memory(op)) {
                t.memory_address=t.operand_mar;
                t.memory_address_ready=true;
                if(is_store(op)) {
                    const auto arg=decode_arg(t.encoding);
                    t.store_data = op==OpCode::ConstToRam ? arg :
                                   op==OpCode::AToRam ? t.operand_a : t.operand_b;
                    t.store_data_ready=true;
                }
            }
            ++t.uop_index;
            t.uop=uop_name(op,t.uop_index,t.uop_count);
            continue;
        }
        t.effect=evaluate_effect(t,true);
        const auto op=decode_op(t.encoding);
        if(is_load(op)) {
            for(std::size_t j=i;j-->0;) {
                const auto& older=queue_[j];
                if(older.effect_ready && older.effect.write_memory && older.effect.memory_address==t.operand_mar) {
                    if(op==OpCode::RamToA) { t.effect.write_a=true; t.effect.a=older.effect.memory_value; }
                    else { t.effect.write_b=true; t.effect.b=older.effect.memory_value; }
                    break;
                }
            }
        }
        t.effect_ready=true;
        resolve_branch(t);
        t.done=true;
        if(t.mispredicted && !redirect_index) redirect_index=i;
    }
    if(redirect_index) {
        const auto pc=queue_[*redirect_index].effect.next_pc;
        queue_.erase(queue_.begin()+static_cast<std::ptrdiff_t>(*redirect_index+1),queue_.end());
        fetch_pc_=pc;
        instruction_memory_.cancel_request();
    }

    int issue_budget=2;
    bool prior_waiting=false;
    for(std::size_t i=0;i<queue_.size() && issue_budget>0;++i) {
        auto& t=queue_[i];
        if(t.done || t.issued) continue;
        if(prior_waiting) break;

        bool blocked=false;
        if(t.uop_index==0) {
            latch_architectural_operands(t);
            const auto reads=t.read_mask;
            for(std::size_t j=0;j<i && !blocked;++j) {
                const auto& older=queue_[j];
                const auto overlap=static_cast<std::uint8_t>(older.write_mask&reads);
                if(!overlap) continue;
                if(!older.effect_ready) { blocked=true; break; }
                auto forward=[&](std::uint8_t bit) {
                    if(bit==reg_a_mask && older.effect.write_a) t.operand_a=older.effect.a;
                    else if(bit==reg_b_mask && older.effect.write_b) t.operand_b=older.effect.b;
                    else if(bit==reg_mar_mask && older.effect.write_mar) t.operand_mar=older.effect.mar;
                    else if(bit==reg_flags_mask && older.effect.write_flags) {
                        t.operand_zero=older.effect.zero; t.operand_negative=older.effect.negative; t.operand_carry=older.effect.carry;
                    } else if(bit==reg_display_mask && older.effect.write_display_register) t.operand_display=older.effect.display_register;
                };
                for(std::uint8_t bit : {reg_a_mask,reg_b_mask,reg_mar_mask,reg_flags_mask,reg_display_mask}) if(overlap&bit) forward(bit);
            }
        }

        const auto op=decode_op(t.encoding);
        const bool final_uop=t.uop_index+1==t.uop_count;
        if(final_uop && (is_data_memory(op)||op==OpCode::DisplayWrite)) {
            for(std::size_t j=0;j<i;++j) {
                const auto older_op=decode_op(queue_[j].encoding);
                if((is_data_memory(older_op)||older_op==OpCode::DisplayWrite) && !queue_[j].effect_ready) { blocked=true; break; }
            }
        }
        if(blocked) { prior_waiting=true; ++stalls_; break; }

        t.issued=true;
        t.remaining=(final_uop && is_memory_operation(op))?capacitor_ram_service_cycles():1;
        ++issued_uops_;
        --issue_budget;
    }

    while(queue_.size()<8 && !state_.halted) {
        auto first=fetch_token(true);
        if(!first) break;
        queue_.push_back(std::move(*first));
        if(queue_.size()>=8) break;
        auto second=fetch_token(true);
        if(!second) break;
        queue_.push_back(std::move(*second));
    }
    debug_.phase=queue_.empty()?"2-WIDE uOP FRONT-END":"2-WIDE uOP "+queue_.front().uop+" "+std::to_string(queue_.front().uop_index+1)+"/"+std::to_string(queue_.front().uop_count);
}

int CpuExecution::allocate_physical() {
    for(int i=logical_register_count;i<physical_register_count;++i) {
        if(!physical_in_use_[static_cast<std::size_t>(i)]) {
            physical_in_use_[static_cast<std::size_t>(i)]=true;
            physical_ready_[static_cast<std::size_t>(i)]=false;
            physical_values_[static_cast<std::size_t>(i)]=0;
            return i;
        }
    }
    return -1;
}

void CpuExecution::release_physical(int tag) {
    if(tag<logical_register_count || tag>=physical_register_count) return;
    for(const int mapped:rename_map_) if(mapped==tag) return;
    for(const int mapped:committed_map_) if(mapped==tag) return;
    physical_in_use_[static_cast<std::size_t>(tag)]=false;
    physical_ready_[static_cast<std::size_t>(tag)]=false;
}

void CpuExecution::rename_token(Token& token) {
    for(int logical=0;logical<logical_register_count;++logical)
        if(token.read_mask&(1U<<logical)) token.source_physical[static_cast<std::size_t>(logical)]=rename_map_[static_cast<std::size_t>(logical)];

    if(is_branch(decode_op(token.encoding))) {
        token.rename_checkpoint=rename_map_;
        token.has_rename_checkpoint=true;
    }

    for(int logical=0;logical<logical_register_count;++logical) {
        if(!(token.write_mask&(1U<<logical))) continue;
        const int fresh=allocate_physical();
        if(fresh<0) throw std::runtime_error("physical register file exhausted");
        token.stale_physical[static_cast<std::size_t>(logical)]=rename_map_[static_cast<std::size_t>(logical)];
        token.destination_physical[static_cast<std::size_t>(logical)]=fresh;
        rename_map_[static_cast<std::size_t>(logical)]=fresh;
        ++renamed_destinations_;
    }
}

bool CpuExecution::physical_sources_ready(const Token& token) const {
    for(int logical=0;logical<logical_register_count;++logical) {
        if(!(token.read_mask&(1U<<logical))) continue;
        const int tag=token.source_physical[static_cast<std::size_t>(logical)];
        if(tag<0 || !physical_ready_[static_cast<std::size_t>(tag)]) return false;
    }
    return true;
}

void CpuExecution::latch_physical_operands(Token& token) const {
    auto value=[&](int logical)->std::uint8_t {
        const int tag=token.source_physical[static_cast<std::size_t>(logical)];
        return tag>=0?physical_values_[static_cast<std::size_t>(tag)]:0U;
    };
    if(token.read_mask&reg_a_mask) token.operand_a=value(RegA);
    if(token.read_mask&reg_b_mask) token.operand_b=value(RegB);
    if(token.read_mask&reg_mar_mask) token.operand_mar=value(RegMar);
    if(token.read_mask&reg_display_mask) token.operand_display=value(RegDisplay);
    if(token.read_mask&reg_flags_mask) {
        const auto f=value(RegFlags);
        token.operand_zero=(f&1U)!=0; token.operand_negative=(f&2U)!=0; token.operand_carry=(f&4U)!=0;
    }
    token.operands_latched=true;
}

void CpuExecution::writeback_physical(Token& token) {
    const auto& e=token.effect;
    auto write=[&](int logical, bool valid, std::uint8_t value) {
        if(!valid) return;
        const int tag=token.destination_physical[static_cast<std::size_t>(logical)];
        if(tag<0) return;
        physical_values_[static_cast<std::size_t>(tag)]=value;
        physical_ready_[static_cast<std::size_t>(tag)]=true;
    };
    write(RegA,e.write_a,e.a);
    write(RegB,e.write_b,e.b);
    write(RegMar,e.write_mar,e.mar);
    write(RegFlags,e.write_flags,pack_flags(e.zero,e.negative,e.carry));
    write(RegDisplay,e.write_display_register,e.display_register);
}

void CpuExecution::commit_backend_token(Token& token) {
    // ArchitecturalState is the retired ISA-visible state on every complete
    // architecture. Physical-register writeback may happen speculatively, but
    // it is observable only through microarchitectural probes until this
    // ordered completion point.
    state_.ir=token.encoding;
    state_.pc=token.effect.next_pc;
    const auto& e=token.effect;
    if(e.write_a) state_.a=e.a;
    if(e.write_b) state_.b=e.b;
    if(e.write_mar) state_.ram_address=e.mar;
    if(e.write_flags) { state_.zero=e.zero; state_.negative=e.negative; state_.carry=e.carry; }
    if(e.write_display_register) state_.display_register=e.display_register;
    for(int logical=0;logical<logical_register_count;++logical) {
        const int dest=token.destination_physical[static_cast<std::size_t>(logical)];
        if(dest>=0) committed_map_[static_cast<std::size_t>(logical)]=dest;
    }
    if(token.effect.write_memory) write_data_memory(token.effect.memory_address,token.effect.memory_value);
    if(token.effect.write_pixel) state_.display[static_cast<std::size_t>(token.effect.pixel_y)*16U+token.effect.pixel_x]=token.effect.pixel_value;
    if(token.effect.halt) state_.halted=true;
    ++retired_;
    for(const int stale:token.stale_physical) if(stale>=0) release_physical(stale);
}

void CpuExecution::flush_backend_after(std::size_t branch_index, const Token& branch) {
    if(branch.has_rename_checkpoint) rename_map_=branch.rename_checkpoint;
    for(std::size_t i=branch_index+1;i<rob_.size();++i)
        for(const int dest:rob_[i].destination_physical) if(dest>=0) release_physical(dest);
    rob_.erase(rob_.begin()+static_cast<std::ptrdiff_t>(branch_index+1),rob_.end());
    fetch_pc_=branch.effect.next_pc;
    instruction_memory_.cancel_request();
}

void CpuExecution::advance_renamed_backend(RenamedBackendFeatures features) {
    const std::size_t capacity=features.precise_retirement?16U:12U;

    // Commit / ordered completion. Stages 13--16 all keep ISA-visible state
    // ordered; their physical register file may contain completed speculative
    // values earlier, but state_ changes only here.
    int commit_budget=2;
    while(!rob_.empty() && rob_.front().done && commit_budget-->0) {
        auto token=std::move(rob_.front());
        rob_.erase(rob_.begin());
        commit_backend_token(token);
        if(state_.halted) {
            // HALT is a control-flow boundary: every younger renamed token is
            // squashed exactly like younger work after a mispredicted branch.
            for(const auto& younger:rob_)
                for(const int dest:younger.destination_physical) if(dest>=0) {
                    bool mapped=false;
                    for(const int committed:committed_map_) if(committed==dest) { mapped=true; break; }
                    if(!mapped && dest>=logical_register_count && dest<physical_register_count) {
                        physical_in_use_[static_cast<std::size_t>(dest)]=false;
                        physical_ready_[static_cast<std::size_t>(dest)]=false;
                    }
                }
            rename_map_=committed_map_;
            fetch_pc_=state_.pc;
            rob_.clear();
            break;
        }
    }
    if(state_.halted) { debug_.phase="HALTED"; return; }

    std::optional<std::size_t> redirect_index;
    for(std::size_t i=0;i<rob_.size();++i) {
        auto& t=rob_[i];
        if(!t.issued || t.done) continue;
        if(is_memory_operation(decode_op(t.encoding)) && t.uop_index+1==t.uop_count && !t.memory_bypassed) ++memory_wait_cycles_;
        if(--t.remaining>0) continue;
        t.issued=false;
        if(t.uop_index+1<t.uop_count) {
            const auto op=decode_op(t.encoding);
            if(t.uop_index==0 && is_data_memory(op)) {
                t.memory_address=t.operand_mar;
                t.memory_address_ready=true;
                if(is_store(op)) {
                    const auto arg=decode_arg(t.encoding);
                    t.store_data = op==OpCode::ConstToRam ? arg :
                                   op==OpCode::AToRam ? t.operand_a : t.operand_b;
                    t.store_data_ready=true;
                }
            }
            ++t.uop_index;
            t.uop=uop_name(op,t.uop_index,t.uop_count);
            continue;
        }
        t.effect=evaluate_effect(t,true);
        // Stages 15/16 have a small but real LSQ model. Architectural memory
        // still lacks uncommitted stores, so a completing load explicitly checks
        // the youngest older ready store and forwards on an address match.
        if(features.multiple_units && is_load(decode_op(t.encoding))) {
            const auto address=t.memory_address_ready?t.memory_address:t.operand_mar;
            for(std::size_t j=i;j-->0;) {
                const auto& older=rob_[j];
                if(!is_store(decode_op(older.encoding)) || !older.memory_address_ready || !older.store_data_ready) continue;
                if(older.memory_address!=address) continue;
                if(decode_op(t.encoding)==OpCode::RamToA) { t.effect.write_a=true; t.effect.a=older.store_data; }
                else { t.effect.write_b=true; t.effect.b=older.store_data; }
                ++load_store_forwards_;
                break;
            }
        }
        t.effect_ready=true;
        resolve_branch(t);
        writeback_physical(t);
        t.done=true;
        if(t.mispredicted && !redirect_index) redirect_index=i;
    }
    if(redirect_index) flush_backend_after(*redirect_index,rob_[*redirect_index]);

    int issue_budget=features.multiple_units?3:2;
    int alu_slots=features.multiple_units?2:1;
    int mem_slots=features.multiple_units?1:1;
    int branch_slots=features.multiple_units?1:1;
    std::optional<std::size_t> oldest_waiting;
    for(std::size_t i=0;i<rob_.size();++i) if(!rob_[i].done && !rob_[i].issued) { oldest_waiting=i; break; }
    bool in_order_blocked=false;

    for(std::size_t i=0;i<rob_.size() && issue_budget>0;++i) {
        auto& t=rob_[i];
        if(t.done || t.issued) continue;
        if(!features.out_of_order && in_order_blocked) break;
        if(t.uop_index==0 && !physical_sources_ready(t)) {
            if(!features.out_of_order) { ++stalls_; in_order_blocked=true; break; }
            continue;
        }

        const auto op=decode_op(t.encoding);
        const bool final_uop=t.uop_index+1==t.uop_count;
        const bool ram_uop=final_uop && is_memory_operation(op);
        const bool ordered_side_effect=final_uop && op==OpCode::DisplayWrite;
        const bool memory_uop=ram_uop || ordered_side_effect;
        const bool branch_uop=is_branch(op);

        t.memory_bypassed=false;
        if(features.multiple_units && ram_uop && is_load(op)) {
            const auto load_address=t.memory_address_ready?t.memory_address:t.operand_mar;
            for(std::size_t j=i;j-->0;) {
                const auto& older=rob_[j];
                if(!is_store(decode_op(older.encoding)) || !older.memory_address_ready || !older.store_data_ready) continue;
                if(older.memory_address==load_address) { t.memory_bypassed=true; break; }
            }
        }

        // Memory ordering evolves with the back end. Stage 13 is in-order,
        // stage 14 uses a deliberately conservative memory queue, and stages
        // 15/16 model the essential LSQ rule: loads may bypass older stores only
        // when those stores have known non-aliasing addresses; a matching ready
        // store forwards its value to the load at completion. Stores themselves
        // only update architectural memory at ordered completion/commit.
        if(memory_uop) {
            bool blocked_by_memory=false;
            if(op==OpCode::DisplayWrite) {
                // Display writes are architecturally ordered side effects.
                for(std::size_t j=0;j<i;++j) {
                    const auto older_op=decode_op(rob_[j].encoding);
                    if(older_op==OpCode::DisplayWrite && !rob_[j].done) { blocked_by_memory=true; break; }
                }
            } else if(features.multiple_units && is_load(op)) {
                // A load may pass older loads and known non-aliasing stores. The
                // AGU uop publishes addresses before the memory uop completes, so
                // this is actual address disambiguation rather than waiting for
                // the whole store to finish. Same-address stores are allowed when
                // their data is known because the load can forward from the SQ.
                const auto load_address=t.memory_address_ready?t.memory_address:t.operand_mar;
                for(std::size_t j=0;j<i;++j) {
                    const auto older_op=decode_op(rob_[j].encoding);
                    if(!is_store(older_op)) continue;
                    const auto& older=rob_[j];
                    if(!older.memory_address_ready) { blocked_by_memory=true; break; }
                    if(older.memory_address==load_address && !older.store_data_ready) { blocked_by_memory=true; break; }
                }
            } else if(!features.multiple_units) {
                // Before the LSU/LSQ stage, preserve memory program order all
                // the way to ordered completion. "done" is not sufficient for
                // an older store: its value is not in architectural memory until
                // the token leaves the head of this queue.
                for(std::size_t j=0;j<i;++j) {
                    const auto older_op=decode_op(rob_[j].encoding);
                    if(is_data_memory(older_op)) { blocked_by_memory=true; break; }
                }
            }
            if(blocked_by_memory) {
                if(!features.out_of_order) { ++stalls_; in_order_blocked=true; break; }
                continue;
            }
        }

        if(ram_uop && !t.memory_bypassed && memory_port_busy(rob_,&t)) {
            if(!features.out_of_order) { ++stalls_; in_order_blocked=true; break; }
            continue;
        }

        if(features.multiple_units) {
            if(ram_uop && !t.memory_bypassed) { if(mem_slots==0) continue; --mem_slots; }
            else if(branch_uop) { if(branch_slots==0) continue; --branch_slots; }
            else { if(alu_slots==0) continue; --alu_slots; }
        }

        if(!t.operands_latched) latch_physical_operands(t);
        t.issued=true;
        t.remaining=ram_uop?(t.memory_bypassed?1:capacitor_ram_service_cycles()):1;
        ++issued_uops_;
        if(features.out_of_order && oldest_waiting && i>*oldest_waiting) ++out_of_order_issues_;
        --issue_budget;
    }

    // Rename/dispatch one or two macro-instructions per cycle. The final three
    // stages are intentionally wider in the front end to feed the issue window.
    const int dispatch_width=2;
    int dispatched=0;
    while(rob_.size()<capacity && dispatched<dispatch_width && !state_.halted) {
        auto fetched=fetch_token(true);
        if(!fetched) break;
        auto t=std::move(*fetched);
        rename_token(t);
        rob_.push_back(std::move(t));
        ++dispatched;
    }

    if(features.precise_retirement) debug_.phase="ROB COMMIT / PRECISE STATE";
    else if(features.multiple_units) debug_.phase="OOO MULTI-UNIT";
    else if(features.out_of_order) debug_.phase="OOO WAKEUP / SELECT";
    else debug_.phase="RENAME / IN-ORDER ISSUE";
}

void CpuExecution::rising_edge() {
    if(state_.halted) { debug_.phase="HALTED"; update_debug(); return; }
    ++cycles_;
    instruction_memory_.tick();
    switch(architecture_) {
        case ArchitectureKind::LiteralFde: advance_sequential(3,"F/D/E"); break;
        case ArchitectureKind::Multicycle: advance_sequential(5,"MULTICYCLE"); break;
        case ArchitectureKind::HardwiredControl: advance_hardwired(); break;
        case ArchitectureKind::Microcoded: advance_microcoded(); break;
        case ArchitectureKind::InstructionCache: advance_microcoded(); break;
        case ArchitectureKind::Pipeline3: advance_pipeline3(); break;
        case ArchitectureKind::Pipeline5: advance_pipeline5(Pipeline5Features::naive()); break;
        case ArchitectureKind::HazardDetection: advance_pipeline5(Pipeline5Features::hazard_detection()); break;
        case ArchitectureKind::Forwarding: advance_pipeline5(Pipeline5Features::forwarding()); break;
        case ArchitectureKind::BranchPrediction: advance_pipeline5(Pipeline5Features::branch_prediction()); break;
        case ArchitectureKind::Superscalar2: advance_superscalar(); break;
        case ArchitectureKind::MicroOps: advance_microops(); break;
        case ArchitectureKind::RegisterRenaming:
            advance_renamed_backend(RenamedBackendFeatures::register_renaming());
            break;
        case ArchitectureKind::OutOfOrder:
            advance_renamed_backend(RenamedBackendFeatures::out_of_order_issue());
            break;
        case ArchitectureKind::MultipleExecutionUnits:
            advance_renamed_backend(RenamedBackendFeatures::multiple_execution_units());
            break;
        case ArchitectureKind::ReorderBuffer:
            advance_renamed_backend(RenamedBackendFeatures::reorder_buffer());
            break;
    }
    update_debug();
}

void CpuExecution::update_debug() {
    debug_.lines.clear();
    debug_.lines.push_back("RAM "+std::to_string(capacitor_ram_service_cycles())+" cyc/access  WAIT "+std::to_string(memory_wait_cycles_));
    debug_.lines.push_back("ROM "+std::to_string(instruction_memory_.dram_reads())+" read  WAIT "+std::to_string(instruction_memory_.dram_wait_cycles()));
    if(architecture_>=ArchitectureKind::InstructionCache)
        debug_.lines.push_back("I$ HIT "+std::to_string(instruction_memory_.cache_hits())+"  MISS "+std::to_string(instruction_memory_.cache_misses())+"  FILL "+std::to_string(instruction_memory_.cache_line_fills()));
    if(architecture_>=ArchitectureKind::HazardDetection)
        debug_.lines.push_back("STALL "+std::to_string(stalls_)+"  FWD "+std::to_string(forwarded_operands_));
    if(architecture_>=ArchitectureKind::BranchPrediction)
        debug_.lines.push_back("PRED "+std::to_string(branch_predictions_)+"  MISS "+std::to_string(branch_mispredictions_));
    if(architecture_>=ArchitectureKind::MicroOps)
        debug_.lines.push_back("uOPS "+std::to_string(issued_uops_)+"  OOO "+std::to_string(out_of_order_issues_));
    if(architecture_>=ArchitectureKind::RegisterRenaming)
        debug_.lines.push_back("RENAME "+std::to_string(renamed_destinations_)+"  LSQ-FWD "+std::to_string(load_store_forwards_));

    char regs[160]{};
    std::snprintf(regs,sizeof(regs),"PC %02X FETCH %02X  A %02X B %02X MAR %02X  Z%d N%d C%d",
                  state_.pc,fetch_pc_,state_.a,state_.b,state_.ram_address,state_.zero?1:0,state_.negative?1:0,state_.carry?1:0);
    debug_.lines.emplace_back(regs);

    if(current_) debug_.lines.push_back(token_text(*current_));
    if(!stages_.empty()) {
        static constexpr std::string_view l5[]{"IF","ID","EX","MEM","WB"};
        for(std::size_t i=0;i<stages_.size();++i) {
            const auto l=stages_.size()==3?(i==0?"IF":i==1?"ID":"EX"):l5[i];
            debug_.lines.push_back(std::string(l)+"  "+(stages_[i]?token_text(*stages_[i]):"-"));
        }
    }
    for(std::size_t i=0;i<std::min<std::size_t>(queue_.size(),6);++i) {
        const auto& t=queue_[i];
        debug_.lines.push_back("Q "+token_text(t)+" "+t.uop+" "+(t.done?"DONE":t.issued?"EXEC":"WAIT"));
    }
    if(!rob_.empty()) {
        debug_.lines.push_back("MAP A->P"+std::to_string(rename_map_[RegA])+" B->P"+std::to_string(rename_map_[RegB])+" MAR->P"+std::to_string(rename_map_[RegMar]));
        for(std::size_t i=0;i<std::min<std::size_t>(rob_.size(),8);++i) {
            const auto& t=rob_[i];
            std::string line=(architecture_==ArchitectureKind::ReorderBuffer?"ROB ":"IQ  ")+token_text(t)+" "+t.uop;
            for(int logical=0;logical<logical_register_count;++logical) {
                const int dest=t.destination_physical[static_cast<std::size_t>(logical)];
                if(dest>=0) { line+=" ->P"+std::to_string(dest); break; }
            }
            line+=t.done?" DONE":t.issued?" EXEC":" WAIT";
            debug_.lines.push_back(std::move(line));
        }
    }
    if(state_.halted) debug_.phase="HALTED";
    else if(debug_.phase.empty()) debug_.phase=std::string{architecture_name(architecture_)};
}

std::string CpuExecution::probe_text(std::string_view role) const {
    const auto r=canonical_probe_role(std::string{role});
    auto hex8=[](std::uint8_t v){char b[8]{};std::snprintf(b,sizeof(b),"%02X",v);return std::string{b};};
    auto token_status=[&](const Token& t){return token_text(t)+" "+t.uop+(t.done?" DONE":t.issued?" EXEC":" WAIT");};
    auto indexed=[&](std::string_view prefix)->std::optional<std::size_t>{
        if(!r.starts_with(prefix)) return std::nullopt;
        auto tail=trim(std::string_view{r}.substr(prefix.size()));
        if(tail.empty() || !std::isdigit(static_cast<unsigned char>(tail.front()))) return std::nullopt;
        std::size_t value{};
        const auto [ptr,ec]=std::from_chars(tail.data(),tail.data()+tail.size(),value);
        if(ec!=std::errc{}) return std::nullopt;
        return value;
    };

    if(r=="PC" || r.find("NEXT PC")!=std::string::npos) return "PC="+hex8(state_.pc)+" F="+hex8(fetch_pc_);
    if(r=="ACC"||r=="A REG"||r.find("ARCH ACC")!=std::string::npos||r.find("ARCH A")!=std::string::npos) return "A="+hex8(state_.a);
    if(r=="B"||r=="B REG") return "B="+hex8(state_.b);
    if(r.find("FETCH 2-WIDE")!=std::string::npos) return "NEXT="+hex8(fetch_pc_)+" +2";
    if(r.find("IN-ORDER ISSUE")!=std::string::npos) return "uOPS="+std::to_string(issued_uops_)+" ST="+std::to_string(stalls_);
    if(r.find("BYPASS")!=std::string::npos) return "FWD="+std::to_string(forwarded_operands_);
    if(r.find("REG FILE")!=std::string::npos && r.find("PHYS")==std::string::npos) return "A="+hex8(state_.a)+" B="+hex8(state_.b);
    if(r.find("RENAME MAP")!=std::string::npos || r.find("MAP ACC")!=std::string::npos||r.find("MAP A")!=std::string::npos)
        return "A->P"+std::to_string(rename_map_[RegA])+" B->P"+std::to_string(rename_map_[RegB]);
    if(r.find("FREE LIST")!=std::string::npos) {
        int free{}; for(int i=logical_register_count;i<physical_register_count;++i) if(!physical_in_use_[static_cast<std::size_t>(i)]) ++free;
        return std::to_string(free)+" FREE";
    }
    if(r.find("BUSY TABLE")!=std::string::npos) {
        int busy{}; for(int i=logical_register_count;i<physical_register_count;++i)
            if(physical_in_use_[static_cast<std::size_t>(i)] && !physical_ready_[static_cast<std::size_t>(i)]) ++busy;
        return std::to_string(busy)+" BUSY";
    }
    if(r.find("PHYS REG FILE")!=std::string::npos)
        return "P"+std::to_string(rename_map_[RegA])+"="+hex8(physical_values_[static_cast<std::size_t>(rename_map_[RegA])])+
               " P"+std::to_string(rename_map_[RegB])+"="+hex8(physical_values_[static_cast<std::size_t>(rename_map_[RegB])]);
    if(r.find("SOURCE TAGS")!=std::string::npos) {
        if(rob_.empty()) return "EMPTY";
        const auto& t=rob_.front();
        return "A:P"+std::to_string(t.source_physical[RegA])+" B:P"+std::to_string(t.source_physical[RegB]);
    }
    if(r.find("RAM")!=std::string::npos||r.find("LOAD/STORE")!=std::string::npos) return "M["+hex8(state_.ram_address)+"]="+hex8(state_.data[state_.ram_address]);
    if(r.find("ALU")!=std::string::npos) return "A="+hex8(state_.a)+" B="+hex8(state_.b)+" Z="+(state_.zero?"1":"0");
    if(r.find("STATE")!=std::string::npos||r.find("CONTROL")!=std::string::npos||r.find("SEQUENCER")!=std::string::npos) return debug_.phase;
    if(r.find("PREDICTOR")!=std::string::npos) return "P="+std::to_string(branch_predictions_)+" M="+std::to_string(branch_mispredictions_);
    if(r=="UOP QUEUE") return queue_.empty()?"EMPTY":std::to_string(queue_.size())+" | "+token_status(queue_.front());
    if(r=="ISSUE QUEUE") {
        int ready{}; for(const auto& t:rob_) if(!t.done && !t.issued && physical_sources_ready(t)) ++ready;
        return std::to_string(rob_.size())+" INFLIGHT / "+std::to_string(ready)+" READY";
    }
    if(r=="WAKEUP") return "OOO="+std::to_string(out_of_order_issues_);
    if(r=="SELECT") return "ISSUED="+std::to_string(issued_uops_);
    if(r=="LSU") return "M["+hex8(state_.ram_address)+"]="+hex8(state_.data[state_.ram_address]);
    if(r=="LSQ") return "FWD="+std::to_string(load_store_forwards_);
    if(r=="BRANCH UNIT") return "P="+std::to_string(branch_predictions_)+" M="+std::to_string(branch_mispredictions_);
    if(r=="ROB") return std::to_string(rob_.size())+" INFLIGHT";
    if(r=="COMMIT") return rob_.empty()?"EMPTY":(rob_.front().done?"HEAD READY":"HEAD WAIT");
    if(r=="ARCH STATE") return "A="+hex8(state_.a)+" B="+hex8(state_.b)+" PC="+hex8(state_.pc);
    if(r=="TARGET") return "FETCH="+hex8(fetch_pc_);
    if(r.find("MISPREDICT")!=std::string::npos) return debug_.phase.find("FLUSH")!=std::string::npos?"FLUSH":"OK";
    if(r.find("ROB HEAD")!=std::string::npos) return rob_.empty()?"EMPTY":"HEAD "+token_status(rob_.front());
    if(r.find("ROB TAIL")!=std::string::npos) return rob_.empty()?"EMPTY":"TAIL "+token_status(rob_.back());
    if(r.find("COMMIT READY")!=std::string::npos) return (!rob_.empty()&&rob_.front().done)?"READY":"WAIT";
    if(r.find("COMMIT VALUE")!=std::string::npos) return "A="+hex8(state_.a);
    if(auto i=indexed("ROB "); i && *i<rob_.size()) return token_status(rob_[*i]);
    if(auto i=indexed("ISSUE ENTRY "); i) return *i<rob_.size()?token_status(rob_[*i]):"EMPTY";
    if(auto i=indexed("LANE "); i) return *i<queue_.size()?token_status(queue_[*i]):"EMPTY";
    if(auto i=indexed("UOP "); i) return *i<queue_.size()?token_status(queue_[*i]):"EMPTY";
    if(r.size()>=2 && r[0]=='P' && std::isdigit(static_cast<unsigned char>(r[1]))) {
        const int tag=std::atoi(r.c_str()+1);
        if(tag>=0 && tag<physical_register_count) {
            if(!physical_in_use_[static_cast<std::size_t>(tag)]) return "FREE";
            return std::string(physical_ready_[static_cast<std::size_t>(tag)]?"READY ":"BUSY ")+hex8(physical_values_[static_cast<std::size_t>(tag)]);
        }
    }

    auto find_line=[&](std::string_view prefix)->std::string{for(const auto& line:debug_.lines)if(line.starts_with(prefix))return line;return {};};
    if(r.find("IF/ID")!=std::string::npos||r=="IF VALID") return find_line("IF  ");
    if(r.find("ID/EX")!=std::string::npos) return find_line("ID  ");
    if(r.find("EX/MEM")!=std::string::npos||r=="EX VALID") return find_line("EX  ");
    if(r.find("MEM/WB")!=std::string::npos) return find_line("MEM  ");
    if(r.find("ISSUE QUEUE")!=std::string::npos) { auto q=find_line("IQ  "); if(q.empty())q=find_line("Q "); return q.empty()?"EMPTY":q; }
    if(r.find("DECODE")!=std::string::npos) { char b[24]{};std::snprintf(b,sizeof(b),"IR=%04X",state_.ir);return b; }
    if(r.find("JUMP")!=std::string::npos) return debug_.phase.find("FLUSH")!=std::string::npos?"FLUSH":"NO FLUSH";
    return {};
}

std::string CpuExecution::probe_hex_text(std::string_view role) const {
    const auto r=canonical_probe_role(std::string{role});
    auto hex8=[](std::uint8_t v){char b[12]{};std::snprintf(b,sizeof(b),"0x%02X",v);return std::string{b};};
    auto hex16=[](std::uint16_t v){char b[12]{};std::snprintf(b,sizeof(b),"0x%04X",v);return std::string{b};};
    auto indexed=[&](std::string_view prefix)->std::optional<std::size_t>{
        if(!r.starts_with(prefix)) return std::nullopt;
        auto tail=trim(std::string_view{r}.substr(prefix.size()));
        std::size_t value{};
        const auto [ptr,ec]=std::from_chars(tail.data(),tail.data()+tail.size(),value);
        if(ec!=std::errc{} || ptr!=tail.data()+tail.size()) return std::nullopt;
        return value;
    };
    auto stage_word=[&](std::size_t index)->std::string{return index<stages_.size()&&stages_[index]?hex16(stages_[index]->encoding):std::string{};};

    if(r=="PC" || r.find("NEXT PC")!=std::string::npos || r=="IF PC") return hex8(state_.pc);
    if(r=="ACC" || r=="A REG" || r.find("ARCH A")!=std::string::npos || r.find("ARCH ACC")!=std::string::npos) return hex8(state_.a);
    if(r=="B" || r=="B REG") return hex8(state_.b);
    if(r=="MAR" || r.find("RAM ADDRESS")!=std::string::npos) return hex8(state_.ram_address);
    if(r=="IR" || r.find("IR SPLIT")!=std::string::npos || r.find("ISA SPLIT")!=std::string::npos) return hex16(state_.ir);
    if(r.find("IF/ID")!=std::string::npos) return stage_word(stages_.size()==3?1U:1U);
    if(r.find("ID/EX")!=std::string::npos) return stage_word(2U);
    if(r.find("EX/MEM")!=std::string::npos) return stage_word(3U);
    if(r.find("MEM/WB")!=std::string::npos) return stage_word(4U);
    if(r.find("TARGET")!=std::string::npos) return hex8(fetch_pc_);
    if(r.find("ROB HEAD")!=std::string::npos) return rob_.empty()?std::string{}:hex16(rob_.front().encoding);
    if(r.find("ROB TAIL")!=std::string::npos) return rob_.empty()?std::string{}:hex16(rob_.back().encoding);
    if(auto i=indexed("ROB ");i && *i<rob_.size()) return hex16(rob_[*i].encoding);
    if(auto i=indexed("ISSUE ENTRY ");i && *i<rob_.size()) return hex16(rob_[*i].encoding);
    if(auto i=indexed("LANE ");i && *i<queue_.size()) return hex16(queue_[*i].encoding);
    if(auto i=indexed("UOP ");i && *i<queue_.size()) return hex16(queue_[*i].encoding);
    if(r.size()>=2 && r[0]=='P' && std::isdigit(static_cast<unsigned char>(r[1]))) {
        const int tag=std::atoi(r.c_str()+1); if(tag>=0&&tag<physical_register_count&&physical_in_use_[static_cast<std::size_t>(tag)]) return hex8(physical_values_[static_cast<std::size_t>(tag)]);
    }
    if(r=="RESULT" && current_) return hex16(current_->encoding);
    return {};
}

} // namespace dls
