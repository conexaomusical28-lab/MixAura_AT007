import { z } from 'zod';
import { createEndpoint } from 'zitejs/backend';
import { createLicense, requireAdmin } from '../lib/license';

export default createEndpoint({
  description: 'Admin: generates a new individual license key for a buyer',
  authenticated: true,
  inputSchema: z.object({ email: z.string().email(), maxDevices: z.number().int().min(1).max(20), orderReference: z.string().optional(), notes: z.string().optional() }),
  outputSchema: z.object({ id: z.string(), key: z.string() }),
  execute: async ({ input, context }) => {
    await requireAdmin(context.user.email);
    return createLicense(input.email, input.maxDevices, 'Admin', input.orderReference ?? '', input.notes ?? '');
  },
});
