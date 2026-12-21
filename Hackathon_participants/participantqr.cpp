#include "participantqr.h"

#include <QPainter>
#include <vector>
#include <algorithm>
#include <cstdint>

namespace {

typedef std::vector<uint8_t> Octets;

// Correction d'erreur M, versions 1..10
const int kEccParBloc[21] = {-1, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26};
const int kNbBlocs[21]    = {-1, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16};
const int kMaxVersion = 20;

int modulesDonnees(int v)
{
    int r = (16 * v + 128) * v + 64;
    if (v >= 2) {
        const int n = v / 7 + 2;
        r -= (25 * n - 10) * n - 55;
        if (v >= 7) r -= 36;
    }
    return r;
}

int codesDonnees(int v) { return modulesDonnees(v) / 8 - kEccParBloc[v] * kNbBlocs[v]; }

uint8_t gfMul(uint8_t x, uint8_t y)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return uint8_t(z);
}

Octets diviseurRs(int deg)
{
    Octets r(deg, 0);
    r[deg - 1] = 1;
    uint8_t racine = 1;
    for (int i = 0; i < deg; ++i) {
        for (int j = 0; j < deg; ++j) {
            r[j] = gfMul(r[j], racine);
            if (j + 1 < deg) r[j] ^= r[j + 1];
        }
        racine = gfMul(racine, 0x02);
    }
    return r;
}

Octets resteRs(const Octets &data, const Octets &div)
{
    Octets r(div.size(), 0);
    for (uint8_t b : data) {
        const uint8_t f = b ^ r[0];
        r.erase(r.begin());
        r.push_back(0);
        for (size_t i = 0; i < r.size(); ++i) r[i] ^= gfMul(div[i], f);
    }
    return r;
}

struct Matrice {
    int taille;
    std::vector<std::vector<bool>> m, fonction;
    explicit Matrice(int t) : taille(t), m(t, std::vector<bool>(t, false)), fonction(t, std::vector<bool>(t, false)) {}

    void setFonction(int x, int y, bool noir) { m[y][x] = noir; fonction[y][x] = true; }
};

bool bit(uint32_t x, int i) { return ((x >> i) & 1) != 0; }

void dessinerFormat(Matrice &q, int masque)
{
    const uint32_t data = (0u << 3) | uint32_t(masque);          // niveau M = 0
    uint32_t rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    const uint32_t bits = ((data << 10) | rem) ^ 0x5412;
    for (int i = 0; i <= 5; ++i) q.setFonction(8, i, bit(bits, i));
    q.setFonction(8, 7, bit(bits, 6));
    q.setFonction(8, 8, bit(bits, 7));
    q.setFonction(7, 8, bit(bits, 8));
    for (int i = 9; i < 15; ++i) q.setFonction(14 - i, 8, bit(bits, i));
    for (int i = 0; i < 8; ++i) q.setFonction(q.taille - 1 - i, 8, bit(bits, i));
    for (int i = 8; i < 15; ++i) q.setFonction(8, q.taille - 15 + i, bit(bits, i));
    q.setFonction(8, q.taille - 8, true);
}

std::vector<int> positionsAlignement(int v)
{
    if (v == 1) return {};
    const int n = v / 7 + 2;
    const int pas = (v == 32) ? 26 : (v * 4 + n * 2 + 1) / (n * 2 - 2) * 2;
    std::vector<int> r(n);
    r[0] = 6;
    for (int i = n - 1, pos = v * 4 + 10; i >= 1; --i, pos -= pas) r[i] = pos;
    return r;
}

void dessinerFonctions(Matrice &q, int v)
{
    const int t = q.taille;
    for (int i = 0; i < t; ++i) { q.setFonction(6, i, i % 2 == 0); q.setFonction(i, 6, i % 2 == 0); }
    auto finder = [&](int x, int y) {
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                const int d = std::max(std::abs(dx), std::abs(dy));
                const int xx = x + dx, yy = y + dy;
                if (xx >= 0 && xx < t && yy >= 0 && yy < t) q.setFonction(xx, yy, d != 2 && d != 4);
            }
    };
    finder(3, 3); finder(t - 4, 3); finder(3, t - 4);
    const std::vector<int> pos = positionsAlignement(v);
    const int n = int(pos.size());
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)) continue;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx)
                    q.setFonction(pos[i] + dx, pos[j] + dy, std::max(std::abs(dx), std::abs(dy)) != 1);
        }
    dessinerFormat(q, 0);
    if (v >= 7) {
        uint32_t rem = uint32_t(v);
        for (int i = 0; i < 12; ++i) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        const uint32_t bits = (uint32_t(v) << 12) | rem;
        for (int i = 0; i < 18; ++i) {
            const bool b = bit(bits, i);
            const int a = t - 11 + i % 3, c = i / 3;
            q.setFonction(a, c, b);
            q.setFonction(c, a, b);
        }
    }
}

void placerCodes(Matrice &q, const Octets &data)
{
    size_t i = 0;
    const int t = q.taille;
    for (int droite = t - 1; droite >= 1; droite -= 2) {
        if (droite == 6) droite = 5;
        for (int vert = 0; vert < t; ++vert)
            for (int j = 0; j < 2; ++j) {
                const int x = droite - j;
                const bool haut = ((droite + 1) & 2) == 0;
                const int y = haut ? t - 1 - vert : vert;
                if (!q.fonction[y][x] && i < data.size() * 8) {
                    q.m[y][x] = bit(data[i >> 3], 7 - int(i & 7));
                    ++i;
                }
            }
    }
}

void appliquerMasque(Matrice &q, int masque)
{
    for (int y = 0; y < q.taille; ++y)
        for (int x = 0; x < q.taille; ++x) {
            bool inv = false;
            switch (masque) {
            case 0: inv = (x + y) % 2 == 0; break;
            case 1: inv = y % 2 == 0; break;
            case 2: inv = x % 3 == 0; break;
            case 3: inv = (x + y) % 3 == 0; break;
            case 4: inv = (x / 3 + y / 2) % 2 == 0; break;
            case 5: inv = x * y % 2 + x * y % 3 == 0; break;
            case 6: inv = (x * y % 2 + x * y % 3) % 2 == 0; break;
            default: inv = ((x + y) % 2 + x * y % 3) % 2 == 0; break;
            }
            if (!q.fonction[y][x] && inv) q.m[y][x] = !q.m[y][x];
        }
}

int penalite(const Matrice &q)
{
    const int t = q.taille;
    int total = 0;
    auto lignes = [&](bool horizontal) {
        for (int a = 0; a < t; ++a) {
            int run = 1;
            for (int b = 1; b < t; ++b) {
                const bool cur = horizontal ? q.m[a][b] : q.m[b][a];
                const bool prev = horizontal ? q.m[a][b - 1] : q.m[b - 1][a];
                if (cur == prev) { ++run; if (run == 5) total += 3; else if (run > 5) total += 1; }
                else run = 1;
            }
            // motif ressemblant à un repère de position
            for (int b = 0; b + 6 < t; ++b) {
                bool ok = true;
                const bool mot[7] = {true, false, true, true, true, false, true};
                for (int k = 0; k < 7 && ok; ++k) ok = (horizontal ? q.m[a][b + k] : q.m[b + k][a]) == mot[k];
                if (ok) total += 40;
            }
        }
    };
    lignes(true);
    lignes(false);
    for (int y = 0; y + 1 < t; ++y)
        for (int x = 0; x + 1 < t; ++x) {
            const bool c = q.m[y][x];
            if (c == q.m[y][x + 1] && c == q.m[y + 1][x] && c == q.m[y + 1][x + 1]) total += 3;
        }
    int noirs = 0;
    for (int y = 0; y < t; ++y) for (int x = 0; x < t; ++x) if (q.m[y][x]) ++noirs;
    const int tot = t * t;
    const int k = (std::abs(noirs * 20 - tot * 10) + tot - 1) / tot - 1;
    total += std::max(0, k) * 10;
    return total;
}

} // namespace

namespace Qr {

int capaciteOctets() { return (codesDonnees(kMaxVersion) * 8 - 4 - 16) / 8; }

QImage image(const QString &texte, int tailleModule, int zoneBlanche)
{
    const QByteArray oct = texte.toUtf8();
    int v = 0;
    for (int k = 1; k <= kMaxVersion; ++k) {
        const int cc = (k <= 9) ? 8 : 16;
        if (4 + cc + int(oct.size()) * 8 <= codesDonnees(k) * 8) { v = k; break; }
    }
    if (v == 0) return QImage();

    // 1) flux de bits
    std::vector<bool> bits;
    auto ajoute = [&](uint32_t val, int n) { for (int i = n - 1; i >= 0; --i) bits.push_back(((val >> i) & 1) != 0); };
    ajoute(0x4, 4);
    ajoute(uint32_t(oct.size()), v <= 9 ? 8 : 16);
    for (char c : oct) ajoute(uint8_t(c), 8);
    const int capaciteBits = codesDonnees(v) * 8;
    for (int i = 0; i < 4 && int(bits.size()) < capaciteBits; ++i) bits.push_back(false);
    while (bits.size() % 8) bits.push_back(false);
    Octets data(bits.size() / 8, 0);
    for (size_t i = 0; i < bits.size(); ++i) if (bits[i]) data[i >> 3] |= uint8_t(1 << (7 - (i & 7)));
    for (uint8_t pad = 0xEC; int(data.size()) < codesDonnees(v); pad ^= 0xEC ^ 0x11) data.push_back(pad);

    // 2) correction d'erreur (Reed-Solomon) et entrelacement des blocs
    const int nbBlocs = kNbBlocs[v], eccLen = kEccParBloc[v];
    const int brut = modulesDonnees(v) / 8;
    const int nbCourts = nbBlocs - brut % nbBlocs;
    const int longCourt = brut / nbBlocs;
    const Octets div = diviseurRs(eccLen);
    std::vector<Octets> blocs;
    for (int i = 0, k = 0; i < nbBlocs; ++i) {
        Octets dat(data.begin() + k, data.begin() + k + longCourt - eccLen + (i < nbCourts ? 0 : 1));
        k += int(dat.size());
        const Octets ecc = resteRs(dat, div);
        if (i < nbCourts) dat.push_back(0);
        dat.insert(dat.end(), ecc.begin(), ecc.end());
        blocs.push_back(dat);
    }
    Octets final;
    for (size_t i = 0; i < blocs[0].size(); ++i)
        for (size_t j = 0; j < blocs.size(); ++j)
            if (int(i) != longCourt - eccLen || int(j) >= nbCourts) final.push_back(blocs[j][i]);

    // 3) matrice
    Matrice q(v * 4 + 17);
    dessinerFonctions(q, v);
    placerCodes(q, final);
    int meilleur = 0, pire = 1 << 30;
    for (int mk = 0; mk < 8; ++mk) {
        appliquerMasque(q, mk);
        dessinerFormat(q, mk);
        const int p = penalite(q);
        if (p < pire) { pire = p; meilleur = mk; }
        appliquerMasque(q, mk);
    }
    appliquerMasque(q, meilleur);
    dessinerFormat(q, meilleur);

    // 4) image
    const int t = q.taille + 2 * zoneBlanche;
    QImage img(t * tailleModule, t * tailleModule, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#0d1b2a"));
    for (int y = 0; y < q.taille; ++y)
        for (int x = 0; x < q.taille; ++x)
            if (q.m[y][x]) p.drawRect((x + zoneBlanche) * tailleModule, (y + zoneBlanche) * tailleModule, tailleModule, tailleModule);
    return img;
}

} // namespace Qr
