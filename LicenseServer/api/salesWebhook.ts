import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { zite } from 'zitejs/db';
import { createLicense, normEmail } from '../lib/license';

/**
 * Sales integration (future): the payment platform posts here ONLY after the payment is confirmed.
 * The webhook URL contains a secret token — possession of the URL is the authorization, so never publish it.
 * Generic body: { event: "payment.confirmed", status: "paid", orderId: "...", email: "buyer@...", maxDevices?: 2 }
 * Idempotent on orderId (gateway retries never create a second license).
 */
export default createEndpoint({
  description: 'Sales webhook: creates a license when the payment platform confirms a paid order',
  webhook: {},
  inputSchema: z.object({ event: z.string().optional(), status: z.string().optional(), orderId: z.string().optional(), email: z.string().optional(), maxDevices: z.number().optional() }),
  outputSchema: z.object({ ok: z.boolean(), message: z.string(), licenseId: z.string().optional() }),
  execute: async ({ input }) => {
    const paid = (input.status ?? '').toLowerCase() === 'paid' || input.event === 'payment.confirmed';
    if (!paid) return { ok: true, message: `ignored: ${input.event ?? input.status ?? 'unknown'}` };
    const orderId = (input.orderId ?? '').trim();
    const email = normEmail(input.email ?? '');
    if (!orderId || !email.includes('@')) return { ok: false, message: 'orderId and email required' };
    const { records } = await zite.licenses.findAll({ filters: { orderReference: orderId }, limit: 1 });
    if (records[0]) return { ok: true, message: 'already issued', licenseId: records[0].id };
    const lic = await createLicense(email, input.maxDevices ?? 2, 'Sales Webhook', orderId);
    // The plaintext key exists only here. Sending it by e-mail requires the Email integration (see LICENCIAMENTO.md).
    // Until then it is NOT persisted: the admin re-issues the key from the panel ("Nova chave") and sends it manually.
    return { ok: true, message: 'license created', licenseId: lic.id };
  },
});
