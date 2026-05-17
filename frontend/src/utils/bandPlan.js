// Common frequency allocations visible in the RTL-SDR tuning range.
// Colors are intentionally distinct but muted for overlay use.
export const BANDS = [
    { name: 'AM BC',    lo:  530e3,    hi:  1700e3,  color: '#4ab866' },
    { name: 'SW',       lo:  1.7e6,    hi:  30e6,    color: '#a06040' },
    { name: 'FM BC',    lo:  87.5e6,   hi:  108e6,   color: '#00e5cc' },
    { name: 'AIR',      lo:  108e6,    hi:  137e6,   color: '#ffb300' },
    { name: '2M HAM',   lo:  144e6,    hi:  148e6,   color: '#6688ff' },
    { name: 'NOAA WX',  lo:  162.4e6,  hi:  162.55e6,color: '#ff4040' },
    { name: 'MARINE',   lo:  156e6,    hi:  174e6,   color: '#44aaff' },
    { name: 'PMR446',   lo:  446e6,    hi:  446.2e6, color: '#cc66cc' },
    { name: '70CM',     lo:  420e6,    hi:  450e6,   color: '#6688ff' },
    { name: 'FRS/GMRS', lo:  462e6,    hi:  467e6,   color: '#cc66cc' },
    { name: 'ISM 433',  lo:  433.05e6, hi:  434.79e6,color: '#ffb300' },
    { name: 'ISM 868',  lo:  868e6,    hi:  868.6e6, color: '#ffb300' },
    { name: 'GSM 900',  lo:  880e6,    hi:  960e6,   color: '#ff6644' },
    { name: 'ISM 915',  lo:  902e6,    hi:  928e6,   color: '#ffb300' },
    { name: 'ADS-B',    lo:  1090e6,   hi:  1090.2e6,color: '#ffff00' },
    { name: 'L-BAND',   lo:  1215e6,   hi:  1300e6,  color: '#00aaff' },
    { name: 'GPS L1',   lo:  1575.2e6, hi:  1575.6e6,color: '#00ff88' },
    { name: 'GLONASS',  lo:  1598e6,   hi:  1606e6,  color: '#88ff44' },
    { name: 'Iridium',  lo:  1616e6,   hi:  1627e6,  color: '#ff88aa' },
];

/**
 * Returns bands that overlap the given frequency range.
 * @param {number} loHz  Lower edge of visible range in Hz
 * @param {number} hiHz  Upper edge of visible range in Hz
 */
export function getBandsInRange(loHz, hiHz) {
    return BANDS.filter(b => b.hi >= loHz && b.lo <= hiHz);
}
