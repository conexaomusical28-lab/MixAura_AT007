import { useEffect, useMemo, useState } from 'react';
import { useAuth, loginWithRedirect, logout } from 'zitejs/auth';
import { adminLicenses, adminCreateLicense, adminUpdateLicense, type AdminLicensesOutputType } from 'zitejs/api';
import { Toaster } from '@project/components/ui/sonner';
import { toast } from 'sonner';
import { cn } from '@project/components/lib/utils';
import KeyPairTool from './KeyPairTool';

type Data = AdminLicensesOutputType;
const fmt = (d: string) => (d ? new Date(d).toLocaleString('pt-BR') : '—');
const btn = 'rounded-md border border-white/15 px-2 py-1 text-xs hover:border-primary';

function CreateForm({ onCreated }: { onCreated: () => void }) {
  const [email, setEmail] = useState(''); const [max, setMax] = useState(2); const [order, setOrder] = useState('');
  const [busy, setBusy] = useState(false); const [key, setKey] = useState('');
  const submit = async () => {
    if (!/^\S+@\S+\.\S+$/.test(email)) return toast.error('E-mail inválido');
    setBusy(true);
    try { const r = await adminCreateLicense({ email, maxDevices: max, orderReference: order }); setKey(r.key); setEmail(''); setOrder(''); onCreated(); }
    catch { toast.error('Falha ao gerar licença'); } finally { setBusy(false); }
  };
  return (
    <div className="rounded-lg border border-white/10 bg-[#100e14] p-4">
      <div className="mb-3 font-bold">Gerar licença</div>
      <div className="flex flex-wrap gap-2">
        <input value={email} onChange={(e) => setEmail(e.target.value)} placeholder="e-mail do comprador" className="min-w-[220px] flex-1 rounded bg-black/60 px-3 py-2 text-sm" />
        <input value={order} onChange={(e) => setOrder(e.target.value)} placeholder="nº do pedido (opcional)" className="w-44 rounded bg-black/60 px-3 py-2 text-sm" />
        <label className="flex items-center gap-1 text-sm">Computadores <input type="number" min={1} max={20} value={max} onChange={(e) => setMax(Number(e.target.value))} className="w-16 rounded bg-black/60 px-2 py-2" /></label>
        <button disabled={busy} onClick={submit} className="rounded-md bg-primary px-4 py-2 text-sm font-semibold text-primary-foreground disabled:opacity-50">{busy ? 'Gerando…' : 'Gerar'}</button>
      </div>
      {key && (
        <div className="mt-3 rounded border border-primary/60 bg-primary/10 p-3">
          <div className="text-xs text-muted-foreground">Chave gerada — copie e envie ao comprador agora. Ela NÃO será exibida novamente (o servidor guarda só o hash).</div>
          <div className="mt-1 select-all font-mono text-lg font-bold text-primary">{key}</div>
          <button onClick={() => navigator.clipboard.writeText(key).then(() => toast('Copiada'))} className={cn(btn, 'mt-2')}>Copiar chave</button>
        </div>
      )}
    </div>
  );
}

export default function AdminPanel() {
  const { user, isLoading } = useAuth();
  const [data, setData] = useState<Data | null>(null);
  const [err, setErr] = useState('');
  const [q, setQ] = useState('');
  const [open, setOpen] = useState<string | null>(null);
  const [newKey, setNewKey] = useState<{ id: string; key: string } | null>(null);

  useEffect(() => { if (!isLoading && !user) loginWithRedirect(); }, [isLoading, user]);
  const load = () => adminLicenses({}).then(setData).catch(() => setErr('Acesso negado. Seu e-mail precisa estar na tabela "License Admins".'));
  useEffect(() => { if (user) load(); }, [user]);

  const list = useMemo(() => (data?.licenses ?? []).filter((l) => `${l.email} ${l.label} ${l.orderReference}`.toLowerCase().includes(q.toLowerCase())), [data, q]);
  const act = async (p: Parameters<typeof adminUpdateLicense>[0], msg: string) => {
    try { const r = await adminUpdateLicense(p); if (r.newKey) setNewKey({ id: p.licenseId!, key: r.newKey }); toast(msg); load(); } catch { toast.error('Falha na operação'); }
  };

  if (isLoading || !user) return <div className="p-8 text-muted-foreground">Carregando…</div>;
  return (
    <div className="min-h-screen bg-[#050407] p-4 text-foreground">
      <Toaster />
      <div className="mx-auto max-w-6xl space-y-4">
        <div className="flex items-center justify-between">
          <div className="text-2xl font-extrabold">MIX AURA <span className="text-primary">· Licenças</span></div>
          <div className="flex items-center gap-3 text-sm text-muted-foreground">{user.email}<button onClick={() => logout()} className={btn}>Sair</button></div>
        </div>
        {err ? <div className="rounded border border-red-500/50 bg-red-500/10 p-4">{err}</div> : (
          <>
            <CreateForm onCreated={load} />
            <div className="rounded-lg border border-white/10 bg-[#100e14] p-4">
              <div className="mb-3 flex items-center justify-between gap-2"><div className="font-bold">Compradores ({list.length})</div>
                <input value={q} onChange={(e) => setQ(e.target.value)} placeholder="Buscar e-mail, chave ou pedido" className="w-72 rounded bg-black/60 px-3 py-1.5 text-sm" /></div>
              {!data ? <div className="text-sm text-muted-foreground">Carregando…</div> : list.length === 0 ? <div className="text-sm text-muted-foreground">Nenhuma licença ainda.</div> : (
                <div className="divide-y divide-white/10">
                  {list.map((l) => {
                    const devs = data.devices.filter((d) => d.licenseId === l.id);
                    const active = devs.filter((d) => d.status === 'Active');
                    return (
                      <div key={l.id} className="py-2 text-sm">
                        <div className="flex flex-wrap items-center gap-3">
                          <button onClick={() => setOpen(open === l.id ? null : l.id)} className="min-w-[230px] text-left font-semibold">{l.email}</button>
                          <span className="font-mono text-xs text-muted-foreground">{l.label}</span>
                          <span className={cn('rounded px-2 py-0.5 text-xs', l.status === 'Active' ? 'bg-green-500/20 text-green-400' : 'bg-red-500/20 text-red-400')}>{l.status === 'Active' ? 'Ativa' : 'Revogada'}</span>
                          <span className="text-xs">{active.length}/{l.maxDevices} PCs</span>
                          <span className="text-xs text-muted-foreground">1ª ativação: {fmt(l.firstActivatedAt)}</span>
                          <div className="ml-auto flex gap-1">
                            {l.status === 'Active'
                              ? <button className={btn} onClick={() => act({ licenseId: l.id, status: 'Revoked' }, 'Licença revogada')}>Revogar</button>
                              : <button className={btn} onClick={() => act({ licenseId: l.id, status: 'Active' }, 'Licença reativada')}>Reativar</button>}
                            <select value={l.maxDevices} onChange={(e) => act({ licenseId: l.id, maxDevices: Number(e.target.value) }, 'Limite alterado')} className="rounded bg-black/60 px-1 text-xs">
                              {[1, 2, 3, 4, 5, 10].map((n) => <option key={n} value={n}>{n} PCs</option>)}
                            </select>
                            <button className={btn} onClick={() => act({ licenseId: l.id, reissueKey: true }, 'Nova chave gerada (a anterior deixou de valer)')}>Nova chave</button>
                          </div>
                        </div>
                        {newKey?.id === l.id && <div className="mt-2 rounded border border-primary/60 bg-primary/10 p-2 font-mono text-primary">{newKey.key} <span className="text-xs text-muted-foreground">(envie ao comprador; não será exibida novamente)</span></div>}
                        {open === l.id && (
                          <div className="mt-2 grid gap-3 rounded bg-black/40 p-3 md:grid-cols-2">
                            <div><div className="mb-1 text-xs font-bold uppercase text-muted-foreground">Dispositivos</div>
                              {devs.length === 0 ? <div className="text-xs text-muted-foreground">Nenhum.</div> : devs.map((d) => (
                                <div key={d.id} className="flex items-center gap-2 py-1 text-xs">
                                  <span className={d.status === 'Active' ? 'text-green-400' : 'text-muted-foreground line-through'}>{d.name}</span>
                                  <span className="font-mono text-muted-foreground">{d.deviceHash.slice(0, 10)}…</span>
                                  <span className="text-muted-foreground">visto {fmt(d.lastSeenAt)}</span>
                                  {d.status === 'Active' && <button className={cn(btn, 'ml-auto')} onClick={() => act({ licenseId: l.id, deviceRecordId: d.id }, 'Dispositivo desativado')}>Desativar</button>}
                                </div>))}
                            </div>
                            <div><div className="mb-1 text-xs font-bold uppercase text-muted-foreground">Histórico</div>
                              {data.events.filter((e) => e.licenseId === l.id).slice(0, 15).map((e) => (
                                <div key={e.id} className="text-xs"><span className={e.result === 'OK' ? 'text-green-400' : 'text-red-400'}>{e.result}</span> {e.event} · {e.detail} · <span className="text-muted-foreground">{fmt(e.createdAt)}</span></div>))}
                            </div>
                          </div>
                        )}
                      </div>
                    );
                  })}
                </div>
              )}
            </div>
            <div className="rounded-lg border border-white/10 bg-[#100e14] p-4">
              <div className="mb-2 font-bold">Tentativas recentes (todas)</div>
              <div className="max-h-56 overflow-auto text-xs">
                {data?.events.slice(0, 60).map((e) => <div key={e.id}><span className={e.result === 'OK' ? 'text-green-400' : 'text-red-400'}>{e.result}</span> {e.event} · {e.email} · {e.detail} · <span className="text-muted-foreground">{fmt(e.createdAt)}</span></div>)}
              </div>
            </div>
            <KeyPairTool />
          </>
        )}
      </div>
    </div>
  );
}
