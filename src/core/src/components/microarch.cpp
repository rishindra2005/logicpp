#include "logicpp/core/components/microarch.hpp"
#include "logicpp/core/components/property_utils.hpp"

namespace logicpp::core {

namespace {
uint8_t compute_addr_width(uint32_t count) {
    if (count <= 1) return 1;
    uint8_t w = 1;
    while ((1ULL << w) < count && w < 64) w++;
    return w;
}
} // namespace

// ============================================================================
// RegisterFile
// ============================================================================
RegisterFile::RegisterFile(ComponentId id, Netlist& netlist, uint32_t reg_count,
                           uint8_t data_width)
    : Component(id, "RegisterFile"),
      reg_count_(reg_count ? reg_count : 32),
      data_width_(data_width ? data_width : 32),
      addr_width_(compute_addr_width(reg_count_)) {
    clk_pin_    = add_port(netlist, "clk",    PinDirection::Input,  1);
    raddr1_pin_ = add_port(netlist, "raddr1", PinDirection::Input,  addr_width_);
    raddr2_pin_ = add_port(netlist, "raddr2", PinDirection::Input,  addr_width_);
    waddr_pin_  = add_port(netlist, "waddr",  PinDirection::Input,  addr_width_);
    wen_pin_    = add_port(netlist, "wen",    PinDirection::Input,  1);
    rdata1_pin_ = add_port(netlist, "rdata1", PinDirection::Output, data_width_);
    rdata2_pin_ = add_port(netlist, "rdata2", PinDirection::Output, data_width_);
    wdata_pin_  = add_port(netlist, "wdata",  PinDirection::Input,  data_width_);

    registers_.resize(reg_count_, LogicVector::all_zeros(data_width_));
}

void RegisterFile::sync_properties() {
    if (const auto* p = get_property("zero_register_zero")) {
        zero_register_zero_ = parse_bool_from_prop(*p, zero_register_zero_);
    }
    if (const auto* p = get_property("write_forwarding")) {
        write_forwarding_ = parse_bool_from_prop(*p, write_forwarding_);
    }
}

void RegisterFile::reset(SimulationEngine& sim) {
    sync_properties();
    for (auto& reg : registers_) {
        reg = LogicVector::all_zeros(data_width_);
    }
    prev_clk_ = Logic4::Zero;
    evaluate(sim);
}

void RegisterFile::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    const auto& raddr1_vec = sim.get_pin_value(raddr1_pin_);
    const auto& raddr2_vec = sim.get_pin_value(raddr2_pin_);
    const auto& waddr_vec  = sim.get_pin_value(waddr_pin_);
    const auto& wdata_vec  = sim.get_pin_value(wdata_pin_);
    Logic4 wen_val         = sim.get_pin_value(wen_pin_)[0];

    bool is_rising_edge = (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One);
    if (is_rising_edge && wen_val == Logic4::One) {
        auto waddr_opt = waddr_vec.to_uint64();
        if (waddr_opt && *waddr_opt < reg_count_) {
            uint64_t waddr = *waddr_opt;
            if (!(zero_register_zero_ && waddr == 0)) {
                registers_[waddr] = wdata_vec;
            }
        }
    }
    prev_clk_ = cur_clk;

    LogicVector rdata1 = compute_read_port(raddr1_vec, wen_val, waddr_vec, wdata_vec);
    LogicVector rdata2 = compute_read_port(raddr2_vec, wen_val, waddr_vec, wdata_vec);

    sim.stage_pin_value(rdata1_pin_, rdata1);
    sim.stage_pin_value(rdata2_pin_, rdata2);
}

LogicVector RegisterFile::compute_read_port(const LogicVector& raddr_vec,
                                            Logic4 wen_val,
                                            const LogicVector& waddr_vec,
                                            const LogicVector& wdata_vec) const {
    auto raddr_opt = raddr_vec.to_uint64();
    if (!raddr_opt || *raddr_opt >= reg_count_) {
        return LogicVector::all_x(data_width_);
    }
    uint64_t raddr = *raddr_opt;
    if (zero_register_zero_ && raddr == 0) {
        return LogicVector::all_zeros(data_width_);
    }

    if (write_forwarding_ && wen_val == Logic4::One) {
        auto waddr_opt = waddr_vec.to_uint64();
        if (waddr_opt && *waddr_opt == raddr) {
            return wdata_vec;
        }
    }
    return registers_[raddr];
}

LogicVector RegisterFile::get_register(size_t index) const {
    if (index >= reg_count_) return LogicVector::all_x(data_width_);
    return (zero_register_zero_ && index == 0) ? LogicVector::all_zeros(data_width_) : registers_[index];
}

void RegisterFile::set_register(size_t index, const LogicVector& val) {
    if (index < reg_count_ && !(zero_register_zero_ && index == 0)) {
        registers_[index] = val;
    }
}

// ============================================================================
// Alu (4-Flag ALU)
// ============================================================================
Alu::Alu(ComponentId id, Netlist& netlist, uint8_t data_width)
    : Component(id, "ALU"), data_width_(data_width ? data_width : 32) {
    a_pin_   = add_port(netlist, "a",   PinDirection::Input,  data_width_);
    b_pin_   = add_port(netlist, "b",   PinDirection::Input,  data_width_);
    op_pin_  = add_port(netlist, "op",  PinDirection::Input,  4);
    out_pin_ = add_port(netlist, "out", PinDirection::Output, data_width_);
    z_pin_   = add_port(netlist, "z",   PinDirection::Output, 1);
    n_pin_   = add_port(netlist, "n",   PinDirection::Output, 1);
    c_pin_   = add_port(netlist, "c",   PinDirection::Output, 1);
    v_pin_   = add_port(netlist, "v",   PinDirection::Output, 1);
}

void Alu::sync_properties() {
    if (const auto* p = get_property("data_width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, data_width_));
        if (w > 0 && w <= 64) data_width_ = w;
    }
}

void Alu::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void Alu::evaluate(SimulationEngine& sim) {
    sync_properties();
    const auto& a_vec  = sim.get_pin_value(a_pin_);
    const auto& b_vec  = sim.get_pin_value(b_pin_);
    const auto& op_vec = sim.get_pin_value(op_pin_);

    if (!op_vec.is_fully_known() || !a_vec.is_fully_known() || !b_vec.is_fully_known()) {
        sim.stage_pin_value(out_pin_, LogicVector::all_x(data_width_));
        sim.stage_pin_value(z_pin_, LogicVector(1, Logic4::X));
        sim.stage_pin_value(n_pin_, LogicVector(1, Logic4::X));
        sim.stage_pin_value(c_pin_, LogicVector(1, Logic4::X));
        sim.stage_pin_value(v_pin_, LogicVector(1, Logic4::X));
        return;
    }

    uint64_t a = a_vec.to_uint64().value();
    uint64_t b = b_vec.to_uint64().value();
    uint32_t op = static_cast<uint32_t>(op_vec.to_uint64().value() & 0xF);

    uint64_t mask = (data_width_ >= 64) ? ~0ULL : ((1ULL << data_width_) - 1ULL);
    uint64_t sign_bit = 1ULL << (data_width_ - 1);
    a &= mask;
    b &= mask;

    uint64_t result = 0;
    uint8_t carry = 0;
    uint8_t overflow = 0;

    switch (op) {
        case 0x0: { // ALU_ADD
            uint64_t raw = a + b;
            result = raw & mask;
            carry = static_cast<uint8_t>((data_width_ >= 64) ? ((raw < a) ? 1 : 0) : ((raw > mask) ? 1 : 0));
            bool a_sign = (a & sign_bit) != 0;
            bool b_sign = (b & sign_bit) != 0;
            bool res_sign = (result & sign_bit) != 0;
            overflow = (a_sign == b_sign && a_sign != res_sign) ? 1 : 0;
            break;
        }
        case 0x1: { // ALU_SUB
            uint64_t raw = a - b;
            result = raw & mask;
            carry = (a >= b) ? 1 : 0; // Standard ARM/x86/RISC-V no-borrow convention
            bool a_sign = (a & sign_bit) != 0;
            bool b_sign = (b & sign_bit) != 0;
            bool res_sign = (result & sign_bit) != 0;
            overflow = (a_sign != b_sign && a_sign != res_sign) ? 1 : 0;
            break;
        }
        case 0x2: // ALU_AND
            result = a & b;
            break;
        case 0x3: // ALU_OR
            result = a | b;
            break;
        case 0x4: // ALU_XOR
            result = a ^ b;
            break;
        case 0x5: { // ALU_SLL
            uint32_t shamt = static_cast<uint32_t>(b & (data_width_ - 1));
            result = (a << shamt) & mask;
            break;
        }
        case 0x6: { // ALU_SRL
            uint32_t shamt = static_cast<uint32_t>(b & (data_width_ - 1));
            result = (a >> shamt) & mask;
            break;
        }
        case 0x7: { // ALU_SRA
            uint32_t shamt = static_cast<uint32_t>(b & (data_width_ - 1));
            result = static_cast<uint64_t>(to_signed_int64(a, data_width_) >> shamt) & mask;
            break;
        }
        case 0x8: { // ALU_SLT
            result = (to_signed_int64(a, data_width_) < to_signed_int64(b, data_width_)) ? 1ULL : 0ULL;
            break;
        }
        case 0x9: // ALU_SLTU
            result = (a < b) ? 1 : 0;
            break;
        case 0xA: // ALU_NOR
            result = (~(a | b)) & mask;
            break;
        default:
            result = 0;
            break;
    }

    uint8_t zero = (result == 0) ? 1 : 0;
    uint8_t sign = ((result & sign_bit) != 0) ? 1 : 0;

    sim.stage_pin_value(out_pin_, LogicVector::from_uint64(data_width_, result));
    sim.stage_pin_value(z_pin_, LogicVector(1, zero ? Logic4::One : Logic4::Zero));
    sim.stage_pin_value(n_pin_, LogicVector(1, sign ? Logic4::One : Logic4::Zero));
    sim.stage_pin_value(c_pin_, LogicVector(1, carry ? Logic4::One : Logic4::Zero));
    sim.stage_pin_value(v_pin_, LogicVector(1, overflow ? Logic4::One : Logic4::Zero));
}

// ============================================================================
// MemoryBusController
// ============================================================================
MemoryBusController::MemoryBusController(ComponentId id, Netlist& netlist)
    : Component(id, "MemoryBusController") {
    clk_pin_       = add_port(netlist, "clk",       PinDirection::Input,  1);
    cpu_addr_pin_  = add_port(netlist, "cpu_addr",  PinDirection::Input,  32);
    cpu_wdata_pin_ = add_port(netlist, "cpu_wdata", PinDirection::Input,  32);
    cpu_req_pin_   = add_port(netlist, "cpu_req",   PinDirection::Input,  1);
    cpu_we_pin_    = add_port(netlist, "cpu_we",    PinDirection::Input,  1);
    ram_cs_pin_    = add_port(netlist, "ram_cs",    PinDirection::Output, 1);
    rom_cs_pin_    = add_port(netlist, "rom_cs",    PinDirection::Output, 1);
    mmio_cs_pin_   = add_port(netlist, "mmio_cs",   PinDirection::Output, 1);
}

void MemoryBusController::sync_properties() {
    if (const auto* p = get_property("rom_base"))  rom_base_  = parse_uint64_from_prop(*p, rom_base_);
    if (const auto* p = get_property("rom_size"))  rom_size_  = parse_uint64_from_prop(*p, rom_size_);
    if (const auto* p = get_property("ram_base"))  ram_base_  = parse_uint64_from_prop(*p, ram_base_);
    if (const auto* p = get_property("ram_size"))  ram_size_  = parse_uint64_from_prop(*p, ram_size_);
    if (const auto* p = get_property("mmio_base")) mmio_base_ = parse_uint64_from_prop(*p, mmio_base_);
    if (const auto* p = get_property("mmio_size")) mmio_size_ = parse_uint64_from_prop(*p, mmio_size_);
}

void MemoryBusController::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void MemoryBusController::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 req = sim.get_pin_value(cpu_req_pin_)[0];
    const auto& addr_vec = sim.get_pin_value(cpu_addr_pin_);

    bool ram_sel = false;
    bool rom_sel = false;
    bool mmio_sel = false;

    if (req == Logic4::One && addr_vec.is_fully_known()) {
        uint64_t addr = addr_vec.to_uint64().value();
        if (addr >= ram_base_ && addr < ram_base_ + ram_size_) {
            ram_sel = true;
        } else if (addr >= rom_base_ && addr < rom_base_ + rom_size_) {
            rom_sel = true;
        } else if (addr >= mmio_base_ && addr < mmio_base_ + mmio_size_) {
            mmio_sel = true;
        }
    }

    sim.stage_pin_value(ram_cs_pin_,  LogicVector(1, ram_sel ? Logic4::One : Logic4::Zero));
    sim.stage_pin_value(rom_cs_pin_,  LogicVector(1, rom_sel ? Logic4::One : Logic4::Zero));
    sim.stage_pin_value(mmio_cs_pin_, LogicVector(1, mmio_sel ? Logic4::One : Logic4::Zero));
}

// ============================================================================
// ProgramCounterSequencer
// ============================================================================
ProgramCounterSequencer::ProgramCounterSequencer(ComponentId id, Netlist& netlist, uint8_t width)
    : Component(id, "ProgramCounterSequencer"), width_(width ? width : 32) {
    clk_pin_           = add_port(netlist, "clk",           PinDirection::Input,  1);
    reset_pin_         = add_port(netlist, "reset",         PinDirection::Input,  1);
    branch_taken_pin_  = add_port(netlist, "branch_taken",  PinDirection::Input,  1);
    branch_offset_pin_ = add_port(netlist, "branch_offset", PinDirection::Input,  width_);
    jump_target_pin_   = add_port(netlist, "jump_target",   PinDirection::Input,  width_);
    jump_en_pin_       = add_port(netlist, "jump_en",       PinDirection::Input,  1);
    pc_out_pin_        = add_port(netlist, "pc_out",        PinDirection::Output, width_);
    stall_pin_         = add_port(netlist, "stall",         PinDirection::Input,  1);
}

void ProgramCounterSequencer::sync_properties() {
    if (const auto* p = get_property("width")) {
        auto w = static_cast<uint8_t>(parse_uint64_from_prop(*p, width_));
        if (w > 0 && w <= 64) width_ = w;
    }
    if (const auto* p = get_property("reset_address")) {
        reset_address_ = parse_uint64_from_prop(*p, reset_address_);
    }
    if (const auto* p = get_property("increment_bytes")) {
        increment_bytes_ = static_cast<uint32_t>(parse_uint64_from_prop(*p, increment_bytes_));
    }
}

void ProgramCounterSequencer::reset(SimulationEngine& sim) {
    sync_properties();
    current_pc_ = reset_address_;
    prev_clk_   = Logic4::Zero;
    sim.stage_pin_value(pc_out_pin_, LogicVector::from_uint64(width_, current_pc_));
}

void ProgramCounterSequencer::evaluate(SimulationEngine& sim) {
    sync_properties();
    uint64_t mask = (width_ >= 64) ? ~0ULL : ((1ULL << width_) - 1ULL);

    Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
    Logic4 rst     = sim.get_pin_value(reset_pin_)[0];
    Logic4 br_tk   = sim.get_pin_value(branch_taken_pin_)[0];
    Logic4 jmp_en  = sim.get_pin_value(jump_en_pin_)[0];
    Logic4 stall   = sim.get_pin_value(stall_pin_)[0];

    bool is_rising_edge = (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One);
    if (is_rising_edge) {
        if (rst == Logic4::One) {
            current_pc_ = reset_address_ & mask;
        } else if (stall == Logic4::One) {
            // Freeze / stall
        } else if (jmp_en == Logic4::One) {
            const auto& jmp_vec = sim.get_pin_value(jump_target_pin_);
            if (jmp_vec.is_fully_known()) {
                current_pc_ = jmp_vec.to_uint64().value() & mask;
            }
        } else if (br_tk == Logic4::One) {
            const auto& off_vec = sim.get_pin_value(branch_offset_pin_);
            if (off_vec.is_fully_known()) {
                current_pc_ = (current_pc_ + off_vec.to_uint64().value()) & mask;
            }
        } else {
            current_pc_ = (current_pc_ + increment_bytes_) & mask;
        }
    }
    prev_clk_ = cur_clk;

    sim.stage_pin_value(pc_out_pin_, LogicVector::from_uint64(width_, current_pc_));
}

} // namespace logicpp::core
