#include "hook_decode.h"

namespace ck2se {
namespace hook_internal {
namespace {

enum class Form : std::uint8_t {
    None,
    ModRm,
    Rel8,
    Rel32,
    Moffs,
    UnrelocRel8,
    Invalid,
};

inline constexpr std::uint8_t kImmSpecialB8 = 0xFE;   // size depends on REX.W/66
inline constexpr std::uint8_t kImmSpecialF6 = 0xFD;   // size depends on ModRM /reg

struct FormInfo {
    Form form;
    std::uint8_t imm;
};

constexpr FormInfo info(Form form, std::uint8_t imm = 0) noexcept {
    return {form, imm};
}

bool is_legacy_prefix(std::uint8_t byte) noexcept {
    switch (byte) {
        case 0x26:  // es
        case 0x2E:  // cs
        case 0x36:  // ss
        case 0x3E:  // ds
        case 0x64:  // fs
        case 0x65:  // gs
        case 0x66:  // operand size
        case 0x67:  // address size
        case 0xF0:  // lock
        case 0xF2:  // repne / mandatory prefix
        case 0xF3:  // rep / mandatory prefix
            return true;
        default:
            return false;
    }
}

FormInfo classify_one_byte(std::uint8_t op) noexcept {
    if (op <= 0x3F) {
        const std::uint8_t low = op & 0x07;
        if (low == 6 || low == 7) {
            return info(Form::Invalid);
        }
        if (low == 4) {
            return info(Form::None, 1);
        }
        if (low == 5) {
            return info(Form::None, 4);
        }
        return info(Form::ModRm);
    }

    if (op >= 0x50 && op <= 0x5F) return info(Form::None);  // push/pop r64
    switch (op) {
        case 0x60:
        case 0x61:
        case 0x62:  // EVEX - deliberately refused
            return info(Form::Invalid);
        case 0x63:  // movsxd
            return info(Form::ModRm);
        case 0x68:  // push imm32
            return info(Form::None, 4);
        case 0x69:  // imul r, r/m, imm32
            return info(Form::ModRm, 4);
        case 0x6A:  // push imm8
            return info(Form::None, 1);
        case 0x6B:  // imul r, r/m, imm8
            return info(Form::ModRm, 1);
        case 0x6C:
        case 0x6D:
        case 0x6E:
        case 0x6F:
            return info(Form::Invalid);  // string port I/O
        case 0x80:
            return info(Form::ModRm, 1);
        case 0x81:
            return info(Form::ModRm, 4);
        case 0x82:
            return info(Form::Invalid);
        case 0x83:
            return info(Form::ModRm, 1);
        case 0x90:
        case 0x91:
        case 0x92:
        case 0x93:
        case 0x94:
        case 0x95:
        case 0x96:
        case 0x97:
        case 0x98:
        case 0x99:
        case 0x9B:
        case 0x9C:
        case 0x9D:
        case 0x9E:
        case 0x9F:
            return info(Form::None);
        case 0x9A:
            return info(Form::Invalid);  // call far, invalid in x64
        case 0xA8:
            return info(Form::None, 1);
        case 0xA9:
            return info(Form::None, 4);
        case 0xAA:
        case 0xAB:
        case 0xAC:
        case 0xAD:
        case 0xAE:
        case 0xAF:
            return info(Form::None);  // stos/scas/movs/cmps
        case 0xC0:
        case 0xC1:
            return info(Form::ModRm, 1);
        case 0xC2:  // ret imm16
            return info(Form::None, 2);
        case 0xC3:  // ret
            return info(Form::None);
        case 0xC4:
        case 0xC5:
            return info(Form::Invalid);  // VEX - deliberately refused
        case 0xC6:
            return info(Form::ModRm, 1);
        case 0xC7:
            return info(Form::ModRm, 4);
        case 0xC8:  // enter imm16, imm8
            return info(Form::None, 3);
        case 0xC9:  // leave
            return info(Form::None);
        case 0xCA:  // retf imm16
            return info(Form::None, 2);
        case 0xCB:  // retf
            return info(Form::None);
        case 0xCC:  // int3
            return info(Form::None);
        case 0xCD:  // int imm8
            return info(Form::None, 1);
        case 0xCE:
            return info(Form::Invalid);
        case 0xCF:  // iretq
            return info(Form::None);
        case 0xD4:
        case 0xD5:
        case 0xD6:
            return info(Form::Invalid);
        case 0xD7:  // xlat
            return info(Form::None);
        case 0xE4:
        case 0xE5:
        case 0xE6:
        case 0xE7:
            return info(Form::None, 1);
        case 0xE8:  // call rel32
            return info(Form::Rel32, 4);
        case 0xE9:  // jmp rel32
            return info(Form::Rel32, 4);
        case 0xEA:
            return info(Form::Invalid);
        case 0xEB:  // jmp rel8
            return info(Form::UnrelocRel8, 1);
        case 0xEC:
        case 0xED:
        case 0xEE:
        case 0xEF:
            return info(Form::None);
        case 0xF1:  // int1
        case 0xF5:  // cmc
            return info(Form::None);
        case 0xF4:  // hlt
            return info(Form::None);
        case 0xF6:
        case 0xF7:
            return info(Form::ModRm, kImmSpecialF6);
        case 0xFE:
            return info(Form::ModRm);
        case 0xFF:
            return info(Form::ModRm);
        default:
            break;
    }

    if (op >= 0x84 && op <= 0x8F) return info(Form::ModRm);
    if (op >= 0xA0 && op <= 0xA3) return info(Form::Moffs);
    if (op >= 0xA4 && op <= 0xA7) return info(Form::None);
    if (op >= 0xB0 && op <= 0xB7) return info(Form::None, 1);
    if (op >= 0xB8 && op <= 0xBF) return info(Form::None, kImmSpecialB8);
    if (op >= 0xD0 && op <= 0xD3) return info(Form::ModRm);
    if (op >= 0xD8 && op <= 0xDF) return info(Form::Invalid);  // x87 refused
    if (op >= 0xE0 && op <= 0xE3) return info(Form::UnrelocRel8, 1);
    if (op >= 0xF8 && op <= 0xFD) return info(Form::None);
    if (op >= 0x70 && op <= 0x7F) return info(Form::Rel8, 1);
    return info(Form::Invalid);
}

FormInfo classify_two_byte(std::uint8_t op) noexcept {
    switch (op) {
        case 0x05:  // syscall
        case 0x06:  // clts
        case 0x07:  // sysret
        case 0x08:  // invd
        case 0x09:  // wbinvd
        case 0x0B:  // ud2
        case 0x0E:  // femms
        case 0x30:
        case 0x31:  // rdtsc
        case 0x32:
        case 0x33:
        case 0x34:
        case 0x35:
        case 0x37:
        case 0x77:  // emms - no ModRM byte
        case 0xA0:
        case 0xA1:
        case 0xA2:  // cpuid
        case 0xA8:
        case 0xA9:
        case 0xAA:
            return info(Form::None);
        case 0x38:
        case 0x3A:
            return info(Form::Invalid);  // three-byte escape, not modelled
        case 0x70:
            return info(Form::ModRm, 1);
        case 0x71:
        case 0x72:
        case 0x73:
            return info(Form::ModRm, 1);
        case 0xA4:
        case 0xA5:
        case 0xAC:
        case 0xAD:
            return info(Form::ModRm, 1);
        case 0xBA:
            return info(Form::ModRm, 1);
        case 0xC2:
        case 0xC4:
        case 0xC5:
        case 0xC6:
            return info(Form::ModRm, 1);
        default:
            break;
    }
    if (op >= 0x00 && op <= 0x03) return info(Form::ModRm);
    if (op >= 0x10 && op <= 0x2F) return info(Form::ModRm);
    if (op >= 0x40 && op <= 0x6F) return info(Form::ModRm);
    if (op >= 0x74 && op <= 0x76) return info(Form::ModRm);
    if (op == 0x7E || op == 0x7F) return info(Form::ModRm);
    if (op >= 0x80 && op <= 0x8F) return info(Form::Rel32, 4);
    if (op >= 0x90 && op <= 0x9F) return info(Form::ModRm);
    if (op == 0xA3 || op == 0xAB || op == 0xAE || op == 0xAF) {
        return info(Form::ModRm);
    }
    if (op >= 0xB0 && op <= 0xBF) return info(Form::ModRm);
    if (op >= 0xC0 && op <= 0xC1) return info(Form::ModRm);
    if (op == 0xC3 || op == 0xC7) return info(Form::ModRm);
    if (op >= 0xC8 && op <= 0xCF) return info(Form::None);  // bswap r
    if (op >= 0xD0) return info(Form::ModRm);               // SSE/MMX block
    return info(Form::Invalid);
}

}  // namespace

DecodeStatus decode_instruction(const std::uint8_t* code,
                                std::size_t available,
                                DecodedInstruction* out) noexcept {
    if (code == nullptr || out == nullptr) {
        return DecodeStatus::UnknownEncoding;
    }

    std::size_t p = 0;
    bool opsize16 = false;
    bool addrsize32 = false;

    std::size_t prefix_count = 0;
    while (p < available && is_legacy_prefix(code[p])) {
        if (code[p] == 0x66) opsize16 = true;
        if (code[p] == 0x67) addrsize32 = true;
        ++p;
        if (++prefix_count > 6) {
            return DecodeStatus::UnknownEncoding;
        }
    }

    if (p >= available) {
        return DecodeStatus::Truncated;
    }

    std::uint8_t rex = 0;
    if (code[p] >= 0x40 && code[p] <= 0x4F) {
        rex = code[p];
        ++p;
    }
    const bool rex_w = (rex & 0x08) != 0;

    if (p >= available) {
        return DecodeStatus::Truncated;
    }

    std::uint8_t opcode = code[p++];
    FormInfo form = info(Form::Invalid);
    bool two_byte = false;
    if (opcode == 0x0F) {
        if (p >= available) {
            return DecodeStatus::Truncated;
        }
        two_byte = true;
        opcode = code[p++];
        form = classify_two_byte(opcode);
    } else {
        form = classify_one_byte(opcode);
    }
    if (form.form == Form::Invalid) {
        return DecodeStatus::UnknownEncoding;
    }

    std::uint8_t rip_disp_offset = kNoOffset;
    std::uint8_t rel_offset = kNoOffset;
    std::uint8_t rel_size = 0;
    std::uint8_t modrm_reg = 0;
    bool no_fallthrough = false;

    const auto imm_by_opsize = [&](std::uint8_t imm64, std::uint8_t imm16,
                                   std::uint8_t imm32) -> std::uint8_t {
        if (rex_w) return imm64;
        return opsize16 ? imm16 : imm32;
    };

    switch (form.form) {
        case Form::None:
        case Form::Moffs:
            break;  // no ModRM byte
        case Form::ModRm: {
            if (p >= available) {
                return DecodeStatus::Truncated;
            }
            const std::uint8_t modrm = code[p++];
            const std::uint8_t mod = modrm >> 6;
            const std::uint8_t reg = (modrm >> 3) & 0x07;
            const std::uint8_t rm = modrm & 0x07;
            modrm_reg = reg;

            if (mod != 3) {
                if (rm == 4) {
                    if (p >= available) {
                        return DecodeStatus::Truncated;
                    }
                    const std::uint8_t sib = code[p++];
                    if (mod == 0 && (sib & 0x07) == 5) {
                        if (p + 4 > available) {
                            return DecodeStatus::Truncated;
                        }
                        p += 4;
                    }
                }
                if (mod == 0 && rm == 5) {
                    if (p + 4 > available) {
                        return DecodeStatus::Truncated;
                    }
                    if (!addrsize32) {
                        rip_disp_offset = static_cast<std::uint8_t>(p);
                    }
                    p += 4;
                } else if (mod == 1) {
                    if (p >= available) {
                        return DecodeStatus::Truncated;
                    }
                    p += 1;
                } else if (mod == 2) {
                    if (p + 4 > available) {
                        return DecodeStatus::Truncated;
                    }
                    p += 4;
                }
            }

            if (!two_byte && opcode == 0xFF && (reg == 4 || reg == 5)) {
                no_fallthrough = true;  // jmp r/m (near or far)
            }
            break;
        }
        case Form::Rel8:
        case Form::UnrelocRel8:
            rel_offset = static_cast<std::uint8_t>(p);
            rel_size = 1;
            p += 1;
            break;
        case Form::Rel32:
            rel_offset = static_cast<std::uint8_t>(p);
            rel_size = 4;
            p += 4;
            break;
        case Form::Invalid:
            return DecodeStatus::UnknownEncoding;
    }

    if (p > available) {
        return DecodeStatus::Truncated;
    }

    std::uint8_t imm = 0;
    if (form.form == Form::Rel8 || form.form == Form::UnrelocRel8 ||
        form.form == Form::Rel32) {
        imm = 0;
    } else if (form.imm == kImmSpecialB8) {
        imm = imm_by_opsize(8, 2, 4);
    } else if (form.imm == kImmSpecialF6) {
        imm = 0;
        if (modrm_reg <= 1) {
            imm = (opcode == 0xF6) ? 1 : imm_by_opsize(4, 2, 4);
        }
    } else if (!two_byte && (opcode == 0x81 || opcode == 0x69 ||
                             opcode == 0xA9 || opcode == 0xC7)) {
        imm = imm_by_opsize(4, 2, 4);
    } else if (form.form == Form::Moffs) {
        imm = addrsize32 ? 4 : 8;
    } else {
        imm = form.imm;
    }

    p += imm;
    if (p > available) {
        return DecodeStatus::Truncated;
    }
    if (p == 0 || p > kMaxInstructionLength) {
        return DecodeStatus::UnknownEncoding;
    }

    if (!two_byte) {
        switch (opcode) {
            case 0xC2:
            case 0xC3:
            case 0xCA:
            case 0xCB:
            case 0xCC:
            case 0xCF:
            case 0xE9:
            case 0xEB:
            case 0xF4:
                no_fallthrough = true;
                break;
            default:
                break;
        }
    } else {
        switch (opcode) {
            case 0x07:  // sysret
            case 0x0B:  // ud2
                no_fallthrough = true;
                break;
            default:
                break;
        }
    }

    out->length = static_cast<std::uint8_t>(p);
    out->rip_disp_offset = rip_disp_offset;
    out->rel_offset = rel_offset;
    out->rel_size = rel_size;
    out->unrelocatable_rel8 =
        (form.form == Form::UnrelocRel8 || form.form == Form::Rel8);
    out->no_fallthrough = no_fallthrough;
    return DecodeStatus::Ok;
}

}  // namespace hook_internal
}  // namespace ck2se
