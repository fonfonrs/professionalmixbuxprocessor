#pragma once
#include <cmath>

namespace mbp {

constexpr double kPi = 3.14159265358979323846;
constexpr double kButterworthQ = 0.70710678118654752;

struct BiquadCoeffs { double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };

namespace design {

inline BiquadCoeffs norm(double b0, double b1, double b2, double a0, double a1, double a2) {
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline BiquadCoeffs lowpass(double fs, double f, double q) {
    const double w = 2.0 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
    return norm((1.0 - c) / 2.0, 1.0 - c, (1.0 - c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
}

inline BiquadCoeffs highpass(double fs, double f, double q) {
    const double w = 2.0 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
    return norm((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + al, -2.0 * c, 1.0 - al);
}

inline BiquadCoeffs peaking(double fs, double f, double q, double db) {
    const double A = std::pow(10.0, db / 40.0), w = 2.0 * kPi * f / fs;
    const double c = std::cos(w), al = std::sin(w) / (2.0 * q);
    return norm(1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
}

inline BiquadCoeffs lowShelf(double fs, double f, double db) {
    const double A = std::pow(10.0, db / 40.0), w = 2.0 * kPi * f / fs;
    const double c = std::cos(w), s = std::sin(w);
    const double al = s / std::sqrt(2.0);          // S = 1
    const double sa = 2.0 * std::sqrt(A) * al;
    return norm(A * ((A + 1) - (A - 1) * c + sa), 2.0 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                (A + 1) + (A - 1) * c + sa, -2.0 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
}

inline BiquadCoeffs highShelf(double fs, double f, double db) {
    const double A = std::pow(10.0, db / 40.0), w = 2.0 * kPi * f / fs;
    const double c = std::cos(w), s = std::sin(w);
    const double al = s / std::sqrt(2.0);
    const double sa = 2.0 * std::sqrt(A) * al;
    return norm(A * ((A + 1) + (A - 1) * c + sa), -2.0 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                (A + 1) - (A - 1) * c + sa, 2.0 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
}

} // namespace design

class Biquad {
public:
    void setCoeffs(const BiquadCoeffs& c) noexcept { k = c; }
    void reset() noexcept { z1 = 0.0; z2 = 0.0; }
    double process(double x) noexcept {
        const double y = k.b0 * x + z1;
        z1 = k.b1 * x - k.a1 * y + z2;
        z2 = k.b2 * x - k.a2 * y;
        return y;
    }
private:
    BiquadCoeffs k;
    double z1 = 0.0, z2 = 0.0;
};

} // namespace mbp
