import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { zite } from 'zitejs/db';
import { generateKey, hashKey, labelFor, logEvent, requireAdmin } from '../lib/license';

export default createEndpoint({
  description: 'Admin: revokes/reactivates a license, re-issues its key, changes its device limit, or deactivates a device',
  authenticated: true,
  inputSchema: z.object({
    licenseId: z.string().optional(),
    status: z.enum(['Active', 'Revoked']).optional(),
    maxDevices: z.number().int().min(1).max(20).optional(),
    deviceRecordId: z.string().optional(),
    reissueKey: z.boolean().optional(),
  }),
  outputSchema: z.object({ ok: z.boolean(), newKey: z.string().optional() }),
  execute: async ({ input, context }) => {
    await requireAdmin(context.user.email);
    const who = `admin=${context.user.email}`;
    if (input.licenseId && (input.status || input.maxDevices)) {
      await zite.licenses.update({ id: input.licenseId, record: { ...(input.status ? { status: input.status } : {}), ...(input.maxDevices ? { maxDevices: input.maxDevices } : {}) } });
      await logEvent(input.status === 'Revoked' ? 'revoke' : input.status === 'Active' ? 'reactivate' : 'set_max_devices', true, `${who} max=${input.maxDevices ?? '-'}`, '', '', input.licenseId);
    }
    if (input.deviceRecordId) {
      await zite.licenseDevices.update({ id: input.deviceRecordId, record: { status: 'Deactivated' } });
      await logEvent('admin_deactivate_device', true, who, '', '', input.licenseId);
    }
    if (input.licenseId && input.reissueKey) {
      const key = generateKey();
      await zite.licenses.update({ id: input.licenseId, record: { keyHash: await hashKey(key), licenseLabel: labelFor(key) } });
      await logEvent('reissue_key', true, who, '', '', input.licenseId);
      return { ok: true, newKey: key };
    }
    return { ok: true };
  },
});
