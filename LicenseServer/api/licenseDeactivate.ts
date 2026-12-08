import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { zite } from 'zitejs/db';
import { activeDevices, findLicenseByKey, logEvent, normEmail } from '../lib/license';

/** Deactivates this computer (or, with targetDeviceId, another one of the buyer's computers = transfer). */
export default createEndpoint({
  description: 'Plugin: deactivates a device from a license, freeing a slot',
  inputSchema: z.object({ email: z.string(), key: z.string(), deviceId: z.string(), targetDeviceId: z.string().optional() }),
  outputSchema: z.object({ ok: z.boolean(), code: z.string(), message: z.string() }),
  execute: async ({ input }) => {
    const email = normEmail(input.email ?? '');
    const lic = input.key ? await findLicenseByKey(input.key) : undefined;
    if (!lic || normEmail(lic.buyerEmail ?? '') !== email) return { ok: false, code: 'invalid_key', message: 'Licença inválida.' };
    const target = (input.targetDeviceId || input.deviceId || '').trim();
    const device = (await activeDevices(lic.id)).find((d) => d.deviceHash === target);
    if (!device) return { ok: true, code: 'not_active', message: 'Este computador já não estava ativado.' };
    await zite.licenseDevices.update({ id: device.id, record: { status: 'Deactivated' } });
    await logEvent('deactivate', true, input.targetDeviceId ? 'remote device' : 'this device', email, target, lic.id);
    return { ok: true, code: 'deactivated', message: 'Licença desativada neste computador.' };
  },
});
