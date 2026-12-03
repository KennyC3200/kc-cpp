// kc::MemoryPool vs new/delete for many small, short-lived objects.
// Build in Release (or with -O2) for meaningful timings

#include <kc/memory/memory_pool.hpp>
#include "benchmark.hpp"

#include <iostream>

struct Particle {
    float m_x, m_y, m_z;
    float m_vx, m_vy, m_vz;
    int m_life;

    Particle(float x, float y, float z)
        : m_x(x), m_y(y), m_z(z)
        , m_vx(0), m_vy(0), m_vz(0)
        , m_life(100) {}
};

int main() {
    // Basic usage
    {
        kc::MemoryPool<Particle, 4> pool;
        Particle* a = pool.Create(1.0f, 2.0f, 3.0f);
        Particle* b = pool.Create(4.0f, 5.0f, 6.0f);
        pool.Destroy(a);

        Particle* c = pool.Create(7.0f, 8.0f, 9.0f);   // reuses a's slot
        std::cout << "freed slot reused: " << (c == a ? "yes" : "no") << '\n';

        {
            // Returned to the free list automatically at scope end
            auto h = pool.Make(0.0f, 0.0f, 0.0f);
            std::cout << "live inside scope: " << pool.Live() << '\n';
        }
        std::cout << "live after scope:  " << pool.Live() << '\n';

        pool.Destroy(b);
        pool.Destroy(c);
        std::cout << "sizeof(Particle) = " << sizeof(Particle) << " bytes"
                  << ", slot size = " << kc::MemoryPool<Particle>::SlotSize() << " bytes\n\n";
    }

    const std::size_t live_target = 100'000;
    const std::size_t ops = 20'000'000;

    double heap_ms = Churn(
        [] { return new Particle(0.0f, 1.0f, 2.0f); },
        [](Particle* p) { delete p; },
        live_target, ops);

    kc::MemoryPool<Particle> pool;
    double pool_ms = Churn(
        [&] { return pool.Create(0.0f, 1.0f, 2.0f); },
        [&](Particle* p) { pool.Destroy(p); },
        live_target, ops);

    std::cout << "new/delete: " << heap_ms << " ms\n"
              << "MemoryPool: " << pool_ms << " ms\n"
              << "speedup   : " << heap_ms / pool_ms << "x\n";
}
