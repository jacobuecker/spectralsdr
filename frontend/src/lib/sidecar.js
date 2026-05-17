const BASE = () => localStorage.getItem('spectral_sidecar_url') ?? 'http://localhost:8080';

export async function get(path) {
    return fetch(`${BASE()}${path}`).then(r => r.json());
}

export async function post(path, body) {
    return fetch(`${BASE()}${path}`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(body),
    }).then(r => r.json());
}

export async function put(path, body) {
    return fetch(`${BASE()}${path}`, {
        method: 'PUT',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(body),
    }).then(r => r.json());
}

export async function del(path) {
    return fetch(`${BASE()}${path}`, { method: 'DELETE' }).then(r => r.json());
}

export function exportUrl(path) {
    return `${BASE()}${path}`;
}
