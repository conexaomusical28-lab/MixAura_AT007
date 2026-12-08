// Server-side helpers for the MIX AURA license server (used only by src/api endpoints).
import { zite } from 'zitejs/db';
import { ZiteError } from 'zitejs/backend';

export const ONLINE_RECHECK_DAYS = 7;   // plugin re-validates after this many days (when online)
export const OFFLINE_GRACE_DAYS = 30;   // plugin keeps working offline up to this many days

const enc = new TextEncoder();
const hex = (b: ArrayBuffer) => [...new Uint8Array(b)].map((x) => x.toString(16).padStart(2, '0')).join('');

export const normEmail = (e: string) => e.trim().toLowerCase();
export const normKey = (k: string) => k.trim().toUpperCase().replace(/[^A-Z0-9]/g, '');
export const sha256 = async (s: string) => hex(await crypto.subtle.digest('SHA-256', enc.encode(s)));
export const hashKey = (k: string) => sha256(`mixaura-license:${normKey(k)}`);

/** Random key like MXAU-7K3Q-9PZD-W2HX-F6RT (≈100 bits). Only its hash is stored. */
export function generateKey() {
  const A = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
  const r = crypto.getRandomValues(new Uint8Array(20));
  const c = [...r].map((x) => A[x % 32]).join('');
  return `MXAU-${c.slice(0, 5)}-${c.slice(5, 10)}-${c.slice(10, 15)}-${c.slice(15, 20)}`;
}
export const labelFor = (key: string) => `MXAU-•••••-${key.slice(-5)}`;

let cachedKey: CryptoKey | null = null;
async function signingKey() {
  if (cachedKey) return cachedKey;
  const b64 = process.env.ZITE_LICENSE_PRIVATE_KEY;
  if (!b64) throw new ZiteError({ code: 'INTERNAL_ERROR', message: 'ZITE_LICENSE_PRIVATE_KEY not set', userFacingMessage: 'Servidor de licenças não configurado.' });
  const der = Uint8Array.from(atob(b64.replace(/\s+/g, '')), (c) => c.charCodeAt(0));
  cachedKey = await crypto.subtle.importKey('pkcs8', der, { name: 'RSASSA-PKCS1-v1_5', hash: 'SHA-256' }, false, ['sign']);
  return cachedKey;
}

/** Signed authorization the plugin stores locally. RSA-2048 PKCS#1 v1.5 / SHA-256 over the exact payload bytes. */
export async function issueToken(licenseId: string, email: string, deviceHash: string) {
  const now = Math.floor(Date.now() / 1000);
  const payload = JSON.stringify({
    v: 1, lic: licenseId, email, dev: deviceHash, iat: now,
    chk: now + ONLINE_RECHECK_DAYS * 86400, exp: now + OFFLINE_GRACE_DAYS * 86400,
  });
  const sig = await crypto.subtle.sign('RSASSA-PKCS1-v1_5', await signingKey(), enc.encode(payload));
  return { payload, signature: hex(sig) };
}

export async function logEvent(event: string, ok: boolean, detail: string, email = '', deviceHash = '', licenseId?: string) {
  await zite.licenseEvents.create({ record: { event, result: ok ? 'OK' : 'Denied', detail, email, deviceHash, ...(licenseId ? { license: licenseId } : {}) } });
}

export async function findLicenseByKey(key: string) {
  const { records } = await zite.licenses.findAll({ filters: { keyHash: await hashKey(key) }, limit: 1 });
  return records[0];
}

export async function activeDevices(licenseId: string) {
  const { records } = await zite.licenseDevices.findAll({ filters: { license: licenseId }, limit: 200 });
  return records.filter((d) => d.status === 'Active');
}

/** Throws unless the signed-in caller is listed in the License Admins table. */
export async function requireAdmin(email: string | undefined) {
  const { records } = await zite.licenseAdmins.findAll({ limit: 200 });
  if (!email || !records.some((r) => normEmail(r.email ?? '') === normEmail(email)))
    throw new ZiteError({ code: 'FORBIDDEN', message: 'not admin', userFacingMessage: 'Acesso restrito ao administrador do Mix Aura.' });
}

/** Creates a license and returns the plaintext key (shown once; only the hash is stored). */
export async function createLicense(email: string, maxDevices: number, source: 'Admin' | 'Sales Webhook', orderReference = '', notes = '') {
  const key = generateKey();
  const rec = await zite.licenses.create({
    record: { licenseLabel: labelFor(key), buyerEmail: normEmail(email), keyHash: await hashKey(key), status: 'Active', maxDevices, source, orderReference, notes },
  });
  await logEvent('license_created', true, `source=${source} order=${orderReference}`, normEmail(email), '', rec.id);
  return { id: rec.id, key };
}
