// Offline wire-format fixture. No DDS, device connection or motor commands.
#include "tactile.hpp"
#include <iostream>

int main() {
    CTouchFingerData sample{};
    for (unsigned i = 0; i < 5; ++i) {
        auto& f = sample.items[i];
        f.status = (i + 1) << 8;
        f.normal_force1 = 125 + i;
        f.tangential_force1 = 50;
        f.tangential_direction1 = 90 * i;
        f.self_proximity1 = 100 + i;
        f.self_proximity2 = 200 + i;
        f.mutual_proximity = 3000000000u + i;
    }
    sample.items[3].tangential_direction1 = 0xffff;
    sample.items[4].status |= 1;
    std::cout << fingertip_json(sample) << '\n';
}
