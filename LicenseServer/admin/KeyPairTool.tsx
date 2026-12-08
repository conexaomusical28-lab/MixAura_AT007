import { useState } from 'react';
import { KeyRound, ShieldCheck } from 'lucide-react';
import { toast } from 'sonner';

const MODULUS_BITS = 3072;
const ALG = { name: 'RSASSA-PKCS1-v1_5', hash: 'SHA-256' } as const;
const b64 = (b: ArrayBuffer) => { let s = ''; new Uint8Array(b).forEach((x) => (s += String.fromCharCode(x))); return btoa(s); };
const b64urlToHex = (s: string) => [...atob(s.replace(/-/g, '+').replace(/_/g, '/'))].map((c) => c.charCodeAt(0).toString(16).padStart(2, '0')).join('');
const pem = (b: string) => `-----BEGIN PUBLIC KEY-----\n${b.match(/.{1,64}/g)!.join('\n')}\n-----END PUBLIC KEY-----`;

type Keys = { priv: string; pubHex: string; pubPem: string; check: string };

/**
 * MIX AURA — RSA key generator. Runs entirely in this browser with WebCrypto (the platform's native, audited
 * cryptography); nothing is sent to any server and nothing is stored. The private key is shown once.
 */
async function generate(): Promise<Keys> {
  const kp = await crypto.subtle.generateKey({ ...ALG, modulusLength: MODULUS_BITS, publicExponent: new Uint8Array([1, 0, 1]) }, true, ['sign', 'verify']);
  const pkcs8 = await crypto.subtle.exportKey('pkcs8', kp.privateKey);
  const jwk = await crypto.subtle.exportKey('jwk', kp.publicKey);
  const spki = await crypto.subtle.exportKey('spki', kp.publicKey);
  const priv = b64(pkcs8);
  const pubHex = b64urlToHex(jwk.n!);

  // Validation: re-import the exported PKCS8 exactly as the server does, sign, verify with the public key.
  const reImported = await crypto.subtle.importKey('pkcs8', Uint8Array.from(atob(priv), (c) => c.charCodeAt(0)), ALG, false, ['sign']);
  const probe = new TextEncoder().encode('MIX AURA key check');
  const sig = await crypto.subtle.sign(ALG.name, reImported, probe);
  const ok = await crypto.subtle.verify(ALG.name, kp.publicKey, sig, probe);
  if (!ok || pubHex.length !== MODULUS_BITS / 4 || jwk.e !== 'AQAB') throw new Error('validation failed');
  return { priv, pubHex, pubPem: pem(b64(spki)), check: `RSA-${MODULUS_BITS} · e=65537 · PKCS8 ${pkcs8.byteLength} bytes · assinatura de teste OK` };
}

function Field({ label, value, onCopy }: { label: string; value: string; onCopy?: () => void }) {
  return (
    <div>
      <div className="mb-1 font-semibold">{label}</div>
      <textarea readOnly value={value} className="h-24 w-full rounded bg-black/60 p-2 font-mono text-[10px]" />
      <button onClick={() => navigator.clipboard.writeText(value).then(() => { toast('Copiado'); onCopy?.(); })} className="mt-1 rounded border border-white/15 px-2 py-1">Copiar</button>
    </div>
  );
}

export default function KeyPairTool() {
  const [keys, setKeys] = useState<Keys | null>(null);
  const [privHidden, setPrivHidden] = useState(false);
  const [busy, setBusy] = useState(false);

  const gen = async () => {
    setBusy(true);
    try { setKeys(await generate()); setPrivHidden(false); }
    catch { toast.error('Falha ao gerar/validar as chaves. Use um navegador atualizado.'); }
    finally { setBusy(false); }
  };

  const configLine = keys ? `inline constexpr const char* kPublicModulusHex = "${keys.pubHex}";` : '';

  return (
    <div className="rounded-lg border border-white/10 bg-[#100e14] p-4">
      <div className="mb-1 flex items-center gap-2 font-bold"><KeyRound size={16} className="text-primary" /> MIX AURA · Gerar chaves RSA</div>
      <p className="mb-3 text-xs text-muted-foreground">
        Configuração única. Gera um par RSA-{MODULUS_BITS} neste navegador (WebCrypto); nada é enviado nem salvo. A chave privada fica só nos Secrets do servidor e
        assina cada licença individualmente. A chave pública vai para o plugin. Gerar de novo invalida todas as ativações já emitidas.
      </p>
      <button disabled={busy} onClick={gen} className="rounded-md bg-primary px-3 py-1.5 text-sm font-semibold text-primary-foreground disabled:opacity-50">{busy ? 'Gerando…' : 'Gerar chaves RSA'}</button>
      {keys && (
        <div className="mt-3 space-y-3 text-xs">
          <div className="flex items-center gap-2 text-green-400"><ShieldCheck size={14} /> {keys.check}</div>
          {privHidden ? (
            <div className="rounded border border-white/10 p-2 text-muted-foreground">Chave privada ocultada. Ela não pode ser exibida novamente — se não a salvou nos Secrets, gere um novo par.</div>
          ) : (
            <div className="rounded border border-red-500/40 bg-red-500/5 p-2">
              <Field label="1) Chave PRIVADA (PKCS8 Base64) → Secret ZITE_LICENSE_PRIVATE_KEY. Nunca coloque no plugin, GitHub ou arquivos de cliente." value={keys.priv} />
              <button onClick={() => setPrivHidden(true)} className="mt-2 rounded bg-red-500/20 px-2 py-1 text-red-300">Já salvei nos Secrets — ocultar</button>
            </div>
          )}
          <Field label="2) Linha pronta para Source/Licensing/LicenseConfig.h (substitua a linha kPublicModulusHex)" value={configLine} />
          <Field label="Chave pública (PEM / SPKI) — para seus registros" value={keys.pubPem} />
        </div>
      )}
    </div>
  );
}
