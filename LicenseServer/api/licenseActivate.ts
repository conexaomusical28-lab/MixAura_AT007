import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { zite } from 'zitejs/db';
import { activeDevices, findLicenseByKey, issueToken, logEvent, normEmail } from '../lib/license';

const out = z.object({ ok: z.boolean(), code: z.string(), message: z.string(), payload: z.string().optional(), signature: z.string().optional() });
const deny = (code: string, message: string) => ({ ok: false, code, message });

export default createEndpoint({
  description: 'Plugin: activates a license on a device and returns a signed authorization',
  inputSchema: z.object({ email: z.string(), key: z.string(), deviceId: z.string(), deviceName: z.string().optional() }),
  outputSchema: out,
  execute: async ({ input }) => {
    const email = normEmail(input.email ?? '');
    const dev = (input.deviceId ?? '').trim();
    if (!email || !input.key || !/^[0-9a-f]{64}$/.test(dev)) return deny('bad_request', 'Dados de ativação incompletos.');

    const lic = await findLicenseByKey(input.key);
    if (!lic) { await logEvent('activate', false, 'invalid key', email, dev); return deny('invalid_key', 'Chave de licença inválida.'); }
    if (normEmail(lic.buyerEmail ?? '') !== email) { await logEvent('activate', false, 'email mismatch', email, dev, lic.id); return deny('email_mismatch', 'Este e-mail não corresponde à licença informada.'); }
    if (lic.status !== 'Active') { await logEvent('activate', false, 'revoked', email, dev, lic.id); return deny('revoked', 'Esta licença foi revogada. Entre em contato com o suporte Mix Aura.'); }

    const devices = await activeDevices(lic.id);
    const now = new Date().toISOString();
    const existing = devices.find((d) => d.deviceHash === dev);
    if (existing) {
      await zite.licenseDevices.update({ id: existing.id, record: { lastSeenAt: now, deviceName: input.deviceName || existing.deviceName } });
    } else {
      const max = lic.maxDevices ?? 2;
      if (devices.length >= max) {
        await logEvent('activate', false, `device limit ${max}`, email, dev, lic.id);
        return deny('device_limit', `Limite de ${max} computadores atingido. Desative a licença em outro computador (botão DESATIVAR) ou peça ao suporte para transferi-la.`);
      }
      await zite.licenseDevices.create({ record: { deviceName: input.deviceName || 'Computador', deviceHash: dev, license: lic.id, status: 'Active', activatedAt: now, lastSeenAt: now } });
    }
    if (!lic.firstActivatedAt) await zite.licenses.update({ id: lic.id, record: { firstActivatedAt: now } });
    await logEvent('activate', true, existing ? 're-activation' : 'new device', email, dev, lic.id);
    return { ok: true, code: 'activated', message: 'Licença ativada com sucesso.', ...(await issueToken(lic.id, email, dev)) };
  },
});
