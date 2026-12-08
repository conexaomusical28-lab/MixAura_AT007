import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { zite } from 'zitejs/db';
import { activeDevices, findLicenseByKey, issueToken, logEvent, normEmail } from '../lib/license';

export default createEndpoint({
  description: 'Plugin: periodic online re-validation; returns a fresh signed authorization',
  inputSchema: z.object({ email: z.string(), key: z.string(), deviceId: z.string() }),
  outputSchema: z.object({ ok: z.boolean(), code: z.string(), message: z.string(), payload: z.string().optional(), signature: z.string().optional() }),
  execute: async ({ input }) => {
    const email = normEmail(input.email ?? '');
    const dev = (input.deviceId ?? '').trim();
    const lic = input.key ? await findLicenseByKey(input.key) : undefined;
    if (!lic || normEmail(lic.buyerEmail ?? '') !== email) { await logEvent('validate', false, 'invalid', email, dev); return { ok: false, code: 'invalid_key', message: 'Licença inválida.' }; }
    if (lic.status !== 'Active') { await logEvent('validate', false, 'revoked', email, dev, lic.id); return { ok: false, code: 'revoked', message: 'Esta licença foi revogada.' }; }
    const device = (await activeDevices(lic.id)).find((d) => d.deviceHash === dev);
    if (!device) { await logEvent('validate', false, 'device not active', email, dev, lic.id); return { ok: false, code: 'device_removed', message: 'Este computador foi desativado da licença. Ative novamente.' }; }
    await zite.licenseDevices.update({ id: device.id, record: { lastSeenAt: new Date().toISOString() } });
    return { ok: true, code: 'valid', message: 'Licença válida.', ...(await issueToken(lic.id, email, dev)) };
  },
});
