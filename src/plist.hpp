// La lista de primos de Gourdon, comprimida.
//
// Guardar pi(y) primos a 64 bits es la segunda partida de memoria del
// algoritmo, por detras de la tabla mu/lpf: 0,326 bytes por unidad de y, un
// 25,7 % del pico medido a y = 4,645e10. Como la lista solo se lee, se puede
// guardar por bloques: un ancla de 64 bits cada STRIDE primos y, por primo, su
// desplazamiento acumulado desde el ancla de su bloque en 16 bits, en mitades
// (todo primo salvo el 2 es impar, asi que la diferencia entre dos de ellos es
// par). Son 2,06 bytes por primo en vez de 8.
//
// El acumulado, y no el hueco al primo anterior, porque p[j] sale entonces de
// dos cargas y una suma sin depender de p[j - 1]: medido aparte, el acceso
// aleatorio queda en 1,09 veces el de la lista plana y el secuencial en 1,44,
// mientras que la variante por huecos de un byte (1,23 bytes por primo) cuesta
// seis veces el acceso aleatorio por la cadena de dependencias, que es lo que
// la descarto. El margen sobra: hasta 4e9 el acumulado maximo dentro de un
// bloque fue 1.870 de 65.535, y crece con el logaritmo.
//
// El indice 0, el 2, va aparte: su hueco al 3 es el unico impar.
#ifndef COUNT_PLIST_HPP
#define COUNT_PLIST_HPP

#include <algorithm>
#include <cstdint>
#include <vector>

#ifndef COUNT_PLIST_SET
#define COUNT_PLIST_SET 1 // 1: comprimida; 0: la lista plana de 64 bits
#endif

class PrimeList {
public:
    static constexpr uint64_t STRIDE = 128;

    void reserve(uint64_t n) {
#if COUNT_PLIST_SET
        if (n > 1) { c_.reserve(n - 1); a_.reserve((n - 1) / STRIDE + 1); }
#else
        v_.reserve(n);
#endif
    }

    void push_back(uint64_t p) {
#if COUNT_PLIST_SET
        if (n_ == 0) { first_ = p; ++n_; return; }
        const uint64_t i = n_ - 1;
        if (i % STRIDE == 0) a_.push_back(p);
        c_.push_back(static_cast<uint16_t>((p - a_.back()) >> 1));
#else
        v_.push_back(p);
#endif
        ++n_;
    }

    // p_(j+1), y UINT64_MAX de j = size() en adelante: varios bucles leen un
    // indice por delante y comparan contra el (era el centinela de la lista
    // plana). La rama se predice siempre, no la toma ninguna iteracion util.
    uint64_t operator[](uint64_t j) const {
        if (j >= n_) [[unlikely]] return UINT64_MAX;
#if COUNT_PLIST_SET
        if (j == 0) return first_;
        const uint64_t i = j - 1;
        return a_[i / STRIDE] + 2 * static_cast<uint64_t>(c_[i]);
#else
        return v_[j];
#endif
    }

    uint64_t size() const { return n_; }

    uint64_t bytes() const {
#if COUNT_PLIST_SET
        return c_.capacity() * sizeof(uint16_t) + a_.capacity() * sizeof(uint64_t);
#else
        return v_.capacity() * sizeof(uint64_t);
#endif
    }

    // El primer indice j < n con p[j] > v, y n si no lo hay: la busqueda
    // binaria va sobre las anclas, que son 128 veces menos, y despues camina
    // dentro del bloque. Sustituye a upper_bound sobre la lista plana.
    uint64_t upper_bound(uint64_t v, uint64_t n) const {
        if (n == 0) return 0;
#if COUNT_PLIST_SET
        if (v < first_) return 0;
        uint64_t lo = 0, hi = a_.size(); // la primera ancla por encima de v
        while (lo < hi) {
            const uint64_t m = lo + (hi - lo) / 2;
            if (a_[m] <= v) lo = m + 1; else hi = m;
        }
        if (lo == 0) return std::min<uint64_t>(1, n); // p[1] > v >= p[0]
        const uint64_t k = lo - 1;
        uint64_t j = 1 + k * STRIDE;
        const uint64_t jend = std::min(n, 1 + (k + 1) * STRIDE);
        while (j < jend && (*this)[j] <= v) ++j;
        return std::min(j, n); // p crece: si el primero por encima de v cae
                               // en n o mas alla, ninguno por debajo sirve
#else
        uint64_t lo = 0, hi = n;
        while (lo < hi) {
            const uint64_t m = lo + (hi - lo) / 2;
            if (v_[m] <= v) lo = m + 1; else hi = m;
        }
        return lo;
#endif
    }
    // El primer indice j < n con p[j] >= v (lower_bound sobre la lista plana).
    uint64_t lower_bound(uint64_t v, uint64_t n) const {
        return v == 0 ? 0 : upper_bound(v - 1, n);
    }

    // Para el control de tablas de COUNT_TABLE_CHECK_SET: las dos partes por
    // separado, que una corrupcion de las anclas no se ve en el acumulado.
    const void* cum_data() const {
#if COUNT_PLIST_SET
        return c_.data();
#else
        return v_.data();
#endif
    }
    uint64_t cum_bytes() const {
#if COUNT_PLIST_SET
        return c_.size() * sizeof(uint16_t);
#else
        return n_ * sizeof(uint64_t);
#endif
    }
    const void* anchor_data() const {
#if COUNT_PLIST_SET
        return a_.data();
#else
        return v_.data(); // sin anclas, pero ningun puntero nulo que sumar
#endif
    }
    uint64_t anchor_bytes() const {
#if COUNT_PLIST_SET
        return a_.size() * sizeof(uint64_t);
#else
        return 0;
#endif
    }

private:
#if COUNT_PLIST_SET
    std::vector<uint16_t> c_; // acumulado en mitades desde el ancla, indice j - 1
    std::vector<uint64_t> a_; // ancla del bloque: p[1 + k * STRIDE]
    uint64_t first_ = 0;      // p[0], el 2
#else
    std::vector<uint64_t> v_;
#endif
    uint64_t n_ = 0;
};

#endif
