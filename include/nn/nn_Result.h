#pragma once

// nn::Result from the NintendoSDK: a 32-bit value returned in w0, zero on success. The module
// is in bits 0-8 and the description in bits 9-21; bits 22 and up are reserved, so a result
// is tested with `value & 0x3fffff`.

namespace nn {

class Result {
public:
    bool IsSuccess() const { return m_Value == 0; }
    bool IsFailure() const { return m_Value != 0; }
    unsigned int GetInnerValueForDebug() const { return m_Value; }

    /** True when the result is this one exactly, whatever the reserved bits hold. */
    bool Is(int module, int description) const {
        return (m_Value & 0x3fffff) == static_cast<unsigned int>(module | description << 9);
    }

private:
    unsigned int m_Value;
};

}  // namespace nn
