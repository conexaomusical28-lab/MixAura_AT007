import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { zite } from 'zitejs/db';
import { requireAdmin } from '../lib/license';

const one = (v: string | string[] | undefined) => (Array.isArray(v) ? v[0] : v) ?? '';

export default createEndpoint({
  description: 'Admin: lists licenses, buyers, devices and recent activation history',
  authenticated: true,
  inputSchema: z.object({}),
  outputSchema: z.object({
    licenses: z.array(z.object({ id: z.string(), label: z.string(), email: z.string(), status: z.string(), maxDevices: z.number(), firstActivatedAt: z.string(), orderReference: z.string(), source: z.string(), createdAt: z.string(), notes: z.string() })),
    devices: z.array(z.object({ id: z.string(), licenseId: z.string(), name: z.string(), deviceHash: z.string(), status: z.string(), activatedAt: z.string(), lastSeenAt: z.string() })),
    events: z.array(z.object({ id: z.string(), licenseId: z.string(), event: z.string(), email: z.string(), result: z.string(), detail: z.string(), createdAt: z.string() })),
  }),
  execute: async ({ context }) => {
    await requireAdmin(context.user.email);
    const [l, d, e] = await Promise.all([
      zite.licenses.findAll({ limit: 2000, sort: [{ field: 'createdAt', direction: 'desc' }] }),
      zite.licenseDevices.findAll({ limit: 2000 }),
      zite.licenseEvents.findAll({ limit: 300, sort: [{ field: 'createdAt', direction: 'desc' }] }),
    ]);
    return {
      licenses: l.records.map((r) => ({ id: r.id, label: r.licenseLabel ?? '', email: r.buyerEmail ?? '', status: r.status ?? '', maxDevices: r.maxDevices ?? 2, firstActivatedAt: r.firstActivatedAt ?? '', orderReference: r.orderReference ?? '', source: r.source ?? '', createdAt: r.createdAt ?? '', notes: r.notes ?? '' })),
      devices: d.records.map((r) => ({ id: r.id, licenseId: one(r.license), name: r.deviceName ?? '', deviceHash: r.deviceHash ?? '', status: r.status ?? '', activatedAt: r.activatedAt ?? '', lastSeenAt: r.lastSeenAt ?? '' })),
      events: e.records.map((r) => ({ id: r.id, licenseId: one(r.license), event: r.event ?? '', email: r.email ?? '', result: r.result ?? '', detail: r.detail ?? '', createdAt: r.createdAt ?? '' })),
    };
  },
});
