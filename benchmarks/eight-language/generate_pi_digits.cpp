#include <mpfr.h>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <cstdint>
#include <string>

int main(int argc, char **argv) {
    constexpr std::size_t digits_needed = 9'000'000;
    if (argc != 2) {
        std::cerr << "usage: generate_pi_digits OUTPUT\n";
        return 2;
    }
    const auto precision = static_cast<mpfr_prec_t>(
        std::ceil(static_cast<double>(digits_needed + 64) * std::log2(10.0))
    );
    mpfr_t pi;
    mpfr_init2(pi, precision);
    mpfr_const_pi(pi, MPFR_RNDN);

    mpfr_exp_t exponent = 0;
    char *decimal = mpfr_get_str(nullptr, &exponent, 10, digits_needed + 1, pi, MPFR_RNDN);
    if (!decimal || exponent != 1) {
        if (decimal) mpfr_free_str(decimal);
        mpfr_clear(pi);
        std::cerr << "MPFR failed to produce the requested decimal expansion\n";
        return 3;
    }

    std::ofstream output(argv[1], std::ios::binary);
    if (!output) {
        mpfr_free_str(decimal);
        mpfr_clear(pi);
        std::cerr << "cannot open output file\n";
        return 4;
    }
    output.write(decimal + 1, static_cast<std::streamsize>(digits_needed));
    const bool ok = output.good();
    std::uint64_t checksum = 0;
    for (std::size_t chunk_index = 0; chunk_index < 1'000'000; ++chunk_index) {
        std::uint32_t value = 0;
        for (std::size_t digit_index = 0; digit_index < 9; ++digit_index)
            value = value * 10u + static_cast<std::uint32_t>(decimal[1 + chunk_index * 9 + digit_index] - '0');
        checksum += value;
    }
    std::ofstream checksum_output(std::string(argv[1]) + ".checksum");
    checksum_output << checksum << "\\n";
    const bool checksum_ok = checksum_output.good();
    output.close();
    mpfr_free_str(decimal);
    mpfr_clear(pi);
    if (!ok || !checksum_ok) {
        std::cerr << "failed writing pi digits\n";
        return 5;
    }
    std::cout << "Wrote " << digits_needed << " decimal digits of pi to " << argv[1] << "\n";
    return 0;
}
