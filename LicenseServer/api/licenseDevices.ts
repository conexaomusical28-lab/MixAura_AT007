import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { activeDevices, findLicenseByKey, normEmail } from '../lib/license';

export default createEndpoint({
  description: 'Plugin: lists the computers activated on a license (for transfer)',
  inputSchema: z.object({ email: z.string(), key: z.string() }),
  outputSchema: z.object({
    ok: z.boolean(), message: z.string(), maxDevices: z.number(),
    devices: z.array(z.object({ deviceId: z.string(), name: z.string(), activatedAt: z.string(), lastSeenAt: z.string() })),
  }),
  execute: async ({ input }) => {
    const lic = input.key ? await findLicenseByKey(input.key) : undefined;
    if (!lic || normEmail(lic.buyerEmail ?? '') !== normEmail(input.email ?? '')) return { ok: false, message: 'Licença inválida.', maxDevices: 0, devices: [] };
    const devices = (await activeDevices(lic.id)).map((d) => ({ deviceId: d.deviceHash ?? '', name: d.deviceName ?? '', activatedAt: d.activatedAt ?? '', lastSeenAt: d.lastSeenAt ?? '' }));
    return { ok: true, message: '', maxDevices: lic.maxDevices ?? 2, devices };
  },
});
