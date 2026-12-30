/*
 * synth.c - tiny fixed-point band for Garage Band: drums, bass, chords, lead.
 *
 * Renders a whole loop at once into a PCM buffer, so playback timing comes
 * from the hardware and never from the UI frame rate. Integer only.
 */
#include "synth.h"

#define RATE 22050u
#define ENV_1 65536
#define ENV_OFF 512

/* Phase step per frame at 22050 Hz for midi notes 24 (C1) .. 96 (C7) */
static const uint32_t NOTE_INC[73] = {
    6370030u, 6748811u, 7150117u, 7575285u,
    8025735u, 8502970u, 9008582u, 9544261u,
    10111792u, 10713070u, 11350103u, 12025015u,
    12740059u, 13497623u, 14300233u, 15150569u,
    16051469u, 17005939u, 18017165u, 19088521u,
    20223584u, 21426141u, 22700205u, 24050030u,
    25480119u, 26995246u, 28600467u, 30301139u,
    32102938u, 34011878u, 36034330u, 38177043u,
    40447168u, 42852281u, 45400411u, 48100060u,
    50960238u, 53990491u, 57200933u, 60602278u,
    64205876u, 68023757u, 72068660u, 76354085u,
    80894335u, 85704563u, 90800821u, 96200119u,
    101920476u, 107980983u, 114401866u, 121204555u,
    128411753u, 136047513u, 144137319u, 152708170u,
    161788671u, 171409126u, 181601643u, 192400238u,
    203840952u, 215961966u, 228803732u, 242409110u,
    256823506u, 272095026u, 288274639u, 305416341u,
    323577341u, 342818251u, 363203285u, 384800477u,
    407681904u,
};
#define INC_OF(n) (NOTE_INC[(int)(n) - 24])

/* Voice gains, in 1/256 of full scale (balanced by measured track RMS) */
#define G_KICK  100
#define G_SNARE 90
#define G_HAT   56
#define G_CLAP  110
#define G_BASS  52
#define G_CHORD 32
#define G_LEAD  52

static int32_t wave_tri(uint32_t ph)
{
    uint32_t t = (ph & 0x80000000u) ? ~ph : ph;
    return (int32_t)(t >> 15) - 32768;
}

/* 25% duty square with no DC offset */
static int32_t wave_sq(uint32_t ph)
{
    return ph < 0x40000000u ? 22500 : -7500;
}

typedef struct { uint32_t ph, inc; int32_t env; int32_t hold; int on; } Osc;

uint32_t synth_render(const Song *s, int16_t *pcm, uint32_t *clipped)
{
    uint32_t total = GB_LOOP_FRAMES[s->tempo];
    Osc bass = { 0, 0, 0, 0, 0 }, lead = { 0, 0, 0, 0, 0 };
    uint32_t ch_ph[3] = { 0, 0, 0 }, ch_inc[3] = { 0, 0, 0 };
    int32_t ch_env = 0, ch_hold = 0;
    int ch_on = 0;
    uint32_t k_ph = 0, k_inc = 0;
    int32_t k_env = 0;
    int k_on = 0;
    int32_t sn_env = 0;
    uint32_t sn_ph = 0;
    int32_t hat_env = 0, hat_prev = 0;
    int32_t clap_env = 0, clap_lp = 0;
    uint32_t noise = 0x2545f491u;
    uint32_t idx = 0, cl = 0;

    for (int step = 0; step < STEPS; step++) {
        uint32_t st0 = ((uint32_t)step * total) / STEPS;
        uint32_t st1 = ((uint32_t)(step + 1) * total) / STEPS;
        uint32_t step_frames = st1 - st0;
        uint16_t bit = (uint16_t)(1u << step);

        if (s->on[TR_DRUM] & bit) {
            const PhraseDef *ph = &GB_TRACKS[TR_DRUM].ph[s->phrase[TR_DRUM]];
            switch (ph->note[step]) {
            case DR_KICK:
                k_inc = INC_OF(50); k_ph = 0; k_env = ENV_1; k_on = 1;
                break;
            case DR_SNARE:
                sn_env = ENV_1 - (ENV_1 >> 3); sn_ph = 0;
                break;
            case DR_HAT:
                hat_env = ENV_1 >> 1;
                break;
            case DR_CLAP:
                clap_env = ENV_1 - (ENV_1 >> 2);
                break;
            }
        }
        if (s->on[TR_BASS] & bit) {
            const PhraseDef *ph = &GB_TRACKS[TR_BASS].ph[s->phrase[TR_BASS]];
            bass.inc = INC_OF(ph->note[step]);
            bass.ph = 0;
            bass.env = ENV_1 - (ENV_1 >> 5);
            bass.hold = (int32_t)((step_frames * 5u) / 8u);
            bass.on = 1;
        }
        if (s->on[TR_CHORD] & bit) {
            const PhraseDef *ph = &GB_TRACKS[TR_CHORD].ph[s->phrase[TR_CHORD]];
            const ChordDef *cd = &GB_CHORDS[ph->note[step] % NUM_CHORDS];
            for (int v = 0; v < 3; v++) { ch_inc[v] = INC_OF(cd->n[v]); ch_ph[v] = 0; }
            ch_env = ENV_1 - (ENV_1 >> 4);
            ch_hold = (int32_t)((step_frames * 3u) / 4u);
            ch_on = 1;
        }
        if (s->on[TR_LEAD] & bit) {
            const PhraseDef *ph = &GB_TRACKS[TR_LEAD].ph[s->phrase[TR_LEAD]];
            lead.inc = INC_OF(ph->note[step]);
            lead.ph = 0;
            lead.env = ENV_1 - (ENV_1 >> 5);
            lead.hold = (int32_t)(step_frames / 2u);
            lead.on = 1;
        }

        for (uint32_t k = 0; k < step_frames; k++) {
            int32_t mix = 0;
            if (k_on) {
                k_ph += k_inc;
                k_inc -= k_inc >> 8;
                mix += (((wave_tri(k_ph) * k_env) >> 16) * G_KICK);
                k_env -= k_env >> 9;
                if (k_env < ENV_OFF) k_on = 0;
            }
            noise ^= noise << 13;
            noise ^= noise >> 17;
            noise ^= noise << 5;
            int32_t nz = (int32_t)(noise >> 16) - 32768;
            if (sn_env > 0) {
                sn_ph += INC_OF(54);
                int32_t body = wave_tri(sn_ph);
                int32_t sn = (nz * 3 + body) >> 2;
                mix += (((sn * sn_env) >> 16) * G_SNARE);
                sn_env -= sn_env >> 10;
                if (sn_env < ENV_OFF) sn_env = 0;
            }
            if (hat_env > 0) {
                int32_t hp = nz - hat_prev;
                mix += (((hp * hat_env) >> 16) * G_HAT);
                hat_env -= hat_env >> 7;
                if (hat_env < 64) hat_env = 0;
            }
            hat_prev = nz;
            if (clap_env > 0) {
                clap_lp += (nz - clap_lp) >> 1;
                mix += (((clap_lp * clap_env) >> 16) * G_CLAP);
                clap_env -= clap_env >> 9;
                if (clap_env < ENV_OFF) clap_env = 0;
            }
            if (bass.on) {
                bass.ph += bass.inc;
                mix += (((wave_tri(bass.ph) * bass.env) >> 16) * G_BASS);
                if (bass.hold > 0) bass.hold--; else bass.env -= bass.env >> 8;
                if (bass.env < ENV_OFF) bass.on = 0;
            }
            if (ch_on) {
                for (int v = 0; v < 3; v++) {
                    ch_ph[v] += ch_inc[v];
                    mix += (((wave_sq(ch_ph[v]) * ch_env) >> 16) * G_CHORD);
                }
                if (ch_hold > 0) ch_hold--; else ch_env -= ch_env >> 9;
                if (ch_env < ENV_OFF) ch_on = 0;
            }
            if (lead.on) {
                lead.ph += lead.inc;
                mix += (((wave_sq(lead.ph) * lead.env) >> 16) * G_LEAD);
                if (lead.hold > 0) lead.hold--; else lead.env -= lead.env >> 10;
                if (lead.env < ENV_OFF) lead.on = 0;
            }
            int32_t out = mix >> 8;
            if (out > 31000) { out = 31000; cl++; }
            else if (out < -31000) { out = -31000; cl++; }
            pcm[idx * 2u] = (int16_t)out;
            pcm[idx * 2u + 1u] = (int16_t)out;
            idx++;
        }
    }

    /* Take out DC, tame the peak, and fade both loop ends to zero so the join
       cannot click. */
    int64_t sum = 0;
    for (uint32_t i = 0; i < total; i++) sum += pcm[i * 2u];
    int32_t dc = (int32_t)(sum / (int64_t)total);
    int32_t peak = 0;
    for (uint32_t i = 0; i < total * 2u; i++) {
        int32_t v = (int32_t)pcm[i] - dc;
        if (v > 31000) v = 31000;
        else if (v < -31000) v = -31000;
        pcm[i] = (int16_t)v;
        int32_t a = v < 0 ? -v : v;
        if (a > peak) peak = a;
    }
    if (peak > 26000) {
        for (uint32_t i = 0; i < total * 2u; i++)
            pcm[i] = (int16_t)(((int32_t)pcm[i] * 26000) / peak);
    }
    const uint32_t seam = 48;
    for (uint32_t i = 0; i < seam; i++) {
        int32_t g = (int32_t)((i * 256u) / seam);
        uint32_t j = total - 1u - i;
        for (int c = 0; c < 2; c++) {
            pcm[i * 2u + (uint32_t)c] = (int16_t)((pcm[i * 2u + (uint32_t)c] * g) >> 8);
            pcm[j * 2u + (uint32_t)c] = (int16_t)((pcm[j * 2u + (uint32_t)c] * g) >> 8);
        }
    }
    if (clipped) *clipped = cl;
    return total;
}
