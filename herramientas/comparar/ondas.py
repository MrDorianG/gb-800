# Compara nuestras 108 ondas en Do4 con las grabaciones pcm1 a pcm10 de polynominal.com.
# Busca la forma de onda de cada una dentro de la grabación de su grupo. Parecido: correlación,
# 1 = idéntica salvo el volumen, 0 = nada que ver.
# Uso: python ondas.py <ondas-do4.f32> <carpeta con pcmN.f32 (frecuencia, canales, muestras)>
# Licencia: GPL v3.
import sys
import numpy as np

SR, L = 44100, 1 << 18
ULTIMA = [14, 35, 45, 61, 70, 74, 91, 97, 106, 108]     # última onda de cada grabación
TRAMO = int(.045 * SR)
DESDE = [0, .03, .06, .1]       # en qué parte de la nota se mira, en segundos

ondas = np.fromfile(sys.argv[1], 'f4').astype('f8').reshape(108, SR)
grab = [np.fromfile(f'{sys.argv[2]}/pcm{g + 1}.f32', 'f4')[2:].astype('f8') for g in range(10)]
esp = [np.fft.rfft(x, L) for x in grab]
sumas = [(np.r_[0, np.cumsum(x)], np.r_[0, np.cumsum(x * x)]) for x in grab]
ini = [int(np.argmax(np.abs(w) > .02 * np.abs(w[:SR // 2]).max())) for w in ondas]


def buscar(t, g):
    """Dónde se parece más el tramo t dentro de la grabación g: (parecido, muestra)."""
    n = len(t)
    t = t - t.mean()
    c = np.fft.irfft(esp[g] * np.conj(np.fft.rfft(t, L)), L)[:len(grab[g]) - n]
    s, q = sumas[g]
    var = (q[n:-1] - q[:-n - 1]) - (s[n:-1] - s[:-n - 1]) ** 2 / n
    c = np.abs(c) / np.sqrt(np.maximum(var, 1e-3 * var.max()) * (t @ t) + 1e-30)
    return float(c.max()), int(c.argmax())


def tramo(o, d):
    a = ini[o] + int(d * SR)
    return ondas[o][a:a + TRAMO]


def grupo(o):
    return next(g for g, u in enumerate(ULTIMA) if o < u)


res = []
for o in range(108):
    r = [(*buscar(tramo(o, d), grupo(o)), d) for d in DESDE if np.abs(tramo(o, d)).max() > 1e-3]
    v, p, d = max(r)
    res.append((v, p - int(d * SR), d, r[0][0]))
V = np.array([r[0] for r in res])
ATAQUE = np.array([r[3] for r in res])
print('Parecido de 0,99 o más: %d ondas | 0,97 o más: %d | 0,9 o más: %d' % ((V >= .99).sum(), (V >= .97).sum(), (V >= .9).sum()))
print('Menos de 0,97:', ', '.join(f'{o + 1} ({V[o]:.2f})' for o in range(108) if V[o] < .97))

# Referencia: la misma búsqueda con una onda que no es
azar = [max(buscar(tramo(q, d), grupo(o))[0] for d in DESDE) for o in range(0, 108, 3) for q in [(o + 54) % 108]]
print('Con una onda equivocada: mediana %.2f, máximo %.2f' % (np.median(azar), max(azar)))

mal = [(a + 1, a + 2) for a in range(107) if grupo(a) == grupo(a + 1) and res[a + 1][1] < res[a][1] - .05 * SR]
print('Pares fuera de orden:', mal or 'ninguno')

# Los ataques que no coinciden: ¿es la cola de la nota anterior?
print('Ataques con parecido menor a 0,9 (primeros 45 ms), solos y sumándoles la onda anterior:')
for o in range(108):
    if ATAQUE[o] >= .9 or V[o] < .97 or grupo(o) != grupo(max(o - 1, 0)):
        continue
    g, p = grupo(o), res[o][1]
    x = grab[g]
    # posición exacta: alrededor de la estimada
    best = (0, 0)
    for e in range(-2200, 2200, 2):
        a = p + e
        if a < 0:
            continue
        s, m = x[a:a + TRAMO], tramo(o, 0)
        k = abs(s @ m) / np.sqrt((s @ s) * (m @ m) + 1e-30)
        best = max(best, (k, a))
    solo, a = best
    s, m = x[a:a + TRAMO], tramo(o, 0)
    r = np.exp(-np.arange(TRAMO) / (SR * .012))
    con = solo
    for q in range(max(0, int(.08 * SR)), int(.35 * SR), 1):
        c = ondas[o - 1][ini[o - 1] + q:][:TRAMO] * r
        A = np.stack([m, c], 1)
        f, *_ = np.linalg.lstsq(A, s, rcond=None)
        e = s - A @ f
        con = max(con, np.sqrt(max(0, 1 - (e @ e) / (s @ s))))
    print('  %3d: %.2f -> %.2f' % (o + 1, solo, con))

# Brillo y afinación, con los tramos que coinciden
N = 1024
xx, yy, xy = np.zeros(N // 2 + 1), np.zeros(N // 2 + 1), np.zeros(N // 2 + 1, complex)
cents = []


def atraso(a, b):
    c = np.fft.irfft(np.fft.rfft(a, 4096) * np.conj(np.fft.rfft(b, 4096)))
    i = max(range(-6, 7), key=lambda k: c[k])
    return i + .5 * (c[i - 1] - c[i + 1]) / (c[i - 1] - 2 * c[i] + c[i + 1])


for o in range(108):
    for d in DESDE:
        m = tramo(o, d)
        if np.abs(m).max() < 1e-3:
            continue
        v, p = buscar(m, grupo(o))
        if v < .985:
            continue
        s = grab[grupo(o)][p:p + TRAMO]
        s = s / np.sqrt(s @ s) * np.sign(s @ m)
        m = m / np.sqrt(m @ m)
        for k in range(0, TRAMO - N + 1, N // 2):
            S, M = np.fft.rfft(s[k:k + N] * np.hanning(N)), np.fft.rfft(m[k:k + N] * np.hanning(N))
            xx += abs(M) ** 2
            yy += abs(S) ** 2
            xy += S * np.conj(M)
        u = TRAMO // 3
        cents.append(-1200 * np.log2(1 + (atraso(s[-u:], m[-u:]) - atraso(s[:u], m[:u])) / (TRAMO - u)))
print('Afinación de la grabación contra la nuestra: mediana %+.2f cents, 80 %% entre %+.2f y %+.2f (%d tramos)' % (np.median(cents), *np.percentile(cents, [10, 90]), len(cents)))
f = np.fft.rfftfreq(N, 1 / SR)
H, coh = 20 * np.log10(abs(xy) / xx), abs(xy) ** 2 / (xx * yy)
ref = H[(f > 300) & (f < 1200)].mean()
print('Brillo: grabación menos nuestro, por banda (entre paréntesis, 1 = medida firme)')
for a, b in [(80, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 12000), (12000, 16000), (16000, 20000)]:
    k = (f >= a) & (f < b)
    W = xx[k] / xx[k].sum()
    print('  %5d a %5d Hz: %+5.1f dB  (%.2f)' % (a, b, (H[k] * W).sum() - ref, (coh[k] * W).sum()))
