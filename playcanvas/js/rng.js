/// Portage JavaScript du System.Random "legacy" .NET / Mono (celui d'Unity).
/// Même suite que le C#, à condition de ne faire que des entiers 32 bits
/// (les valeurs restent dans [0, MBIG], donc les doubles JS suffisent).

export const MBIG = 2147483647;
const MSEED = 161803398;

export class NetRandom {
    constructor(seed) {
        // Normalisation signée 32 bits (comme le cast int de C#)
        seed = seed | 0;
        const subtraction = seed === -2147483648 ? 2147483647 : Math.abs(seed);
        let mj = MSEED - subtraction;
        this.S = new Array(56).fill(0);
        this.S[55] = mj;
        let mk = 1;
        for (let i = 1; i < 55; i++) {
            const ii = (21 * i) % 55;
            this.S[ii] = mk;
            mk = mj - mk;
            if (mk < 0) mk += MBIG;
            mj = this.S[ii];
        }
        for (let k = 1; k < 5; k++) {
            for (let i = 1; i < 56; i++) {
                this.S[i] -= this.S[1 + (i + 30) % 55];
                if (this.S[i] < 0) this.S[i] += MBIG;
            }
        }
        this.inext = 0;
        this.inextp = 21;
    }

    internal() {
        let li = this.inext + 1;
        if (li >= 56) li = 1;
        let lp = this.inextp + 1;
        if (lp >= 56) lp = 1;
        let r = this.S[li] - this.S[lp];
        if (r === MBIG) r -= 1;
        if (r < 0) r += MBIG;
        this.S[li] = r;
        this.inext = li;
        this.inextp = lp;
        return r;
    }

    sample() {
        return this.internal() * (1.0 / MBIG);
    }

    // Équivalent Next() / Next(max) / Next(min, max) de C#
    next(a, b) {
        if (a === undefined) return this.internal();
        if (b === undefined) return Math.trunc(this.sample() * a);
        return Math.trunc(this.sample() * (b - a)) + a;
    }

    nextDouble() {
        return this.sample();
    }
}
