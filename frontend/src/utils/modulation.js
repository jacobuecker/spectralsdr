export const MODULATION_COLORS = {
    'FM':        '#00e5cc',
    'AM-DSB-WC': '#00e5cc',
    'AM-SSB-WC': '#00e5cc',
    'AM-DSB-SC': '#4dd0c4',
    'AM-SSB-SC': '#4dd0c4',
    'BPSK':      '#4fc3f7',
    'QPSK':      '#4fc3f7',
    '8PSK':      '#29b6f6',
    '16PSK':     '#0288d1',
    '32PSK':     '#01579b',
    '16QAM':     '#ab47bc',
    '32QAM':     '#9c27b0',
    '64QAM':     '#7b1fa2',
    '128QAM':    '#6a1b9a',
    '256QAM':    '#4a148c',
    'OOK':       '#ffb300',
    '4ASK':      '#ffa000',
    '8ASK':      '#ff8f00',
    'GMSK':      '#66bb6a',
    'OQPSK':     '#43a047',
    '16APSK':    '#ef5350',
    '32APSK':    '#e53935',
    '64APSK':    '#c62828',
    '128APSK':   '#b71c1c',
};

export function modulationColor(mod) {
    return MODULATION_COLORS[mod] ?? '#8a9bb0';
}

export function hexToRgba(hex, alpha) {
    const r = parseInt(hex.slice(1, 3), 16);
    const g = parseInt(hex.slice(3, 5), 16);
    const b = parseInt(hex.slice(5, 7), 16);
    return `rgba(${r},${g},${b},${alpha})`;
}
