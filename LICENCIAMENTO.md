# MIX AURA AUTO TUNE — Sistema de Licenças

## Arquitetura
- **Plugin (VST3)** — `Source/Licensing/LicenseManager.*` + tela `Source/GUI/ActivationPanel.*`.
  Rede apenas em thread própria; o áudio só lê um `std::atomic<bool>`. Sem licença o plugin passa o sinal original
  (com a mesma latência), sem cortes. O algoritmo de afinação NÃO foi alterado.
- **Servidor de licenças** — app Zite "Mix Aura Tune" (id `dj9qhhmm8u`), HTTPS. Código-fonte: pasta `LicenseServer/`
  (cópia de `apps/mix-aura-tune/src/api`, `src/lib/license.ts`, `src/admin`). Tabelas: Licenses, License Devices,
  License Events, License Admins.
- **Painel administrativo** — `https://<seu-app>/admin` (login + e-mail presente na tabela *License Admins*).

## Segurança
- Chave do comprador: `MXAU-XXXXX-XXXXX-XXXXX-XXXXX` (~100 bits aleatórios). O servidor guarda só o **hash SHA-256**.
- Nenhuma chave universal no plugin. O plugin contém apenas a **chave pública** RSA-3072.
- Autorização = JSON `{lic,email,dev,iat,chk,exp}` assinado pelo servidor (RSA PKCS#1 v1.5 / SHA-256).
  Qualquer alteração manual invalida a assinatura. O arquivo local (`%APPDATA%\MixAura\license.dat`) é cifrado com
  chave derivada do dispositivo — copiado para outro PC não funciona.
- Dispositivo: SHA-256 de identificadores do sistema (ID único do SO + ID do sistema de arquivos), não só o MAC.
- Só HTTPS é aceito pelo plugin.

## Online / offline (compra única, sem assinatura)
- Ativação exige internet. Revalida a cada **7 dias** quando há conexão (e ao abrir o plugin).
- Sem internet funciona por até **30 dias** desde a última validação; a tela avisa quantos dias restam.
- Queda de internet nunca bloqueia; só bloqueia se o servidor responder "revogada", "chave inválida" ou "dispositivo removido",
  ou se passar 30 dias sem validar.
- Valores em `LicenseServer/lib/license.ts` (`ONLINE_RECHECK_DAYS`, `OFFLINE_GRACE_DAYS`).

## Configuração (uma vez) — OBRIGATÓRIA antes de vender
1. Publique o app Mix Aura Tune no Zite (o plugin chama `https://workflows.zite.com/public/dj9qhhmm8u/api/...`).
2. Na tabela **License Admins** do banco de dados, adicione o seu e-mail.
3. Abra `/admin`, faça login, clique **Gerar chaves RSA**:
   - cole a **chave privada** no Secret `ZITE_LICENSE_PRIVATE_KEY` (Configurações → Secrets);
   - cole a **chave pública (hex)** em `Source/Licensing/LicenseConfig.h` → `kPublicModulusHex`.
4. Compile o plugin (`COMPILAR_E_INSTALAR.bat`). Sem a chave pública, o plugin mostra "licenciamento não configurado".
   ⚠ Gerar novo par depois invalida todas as autorizações já emitidas.

## Administração (/admin)
- **Gerar licença**: e-mail do comprador, nº do pedido, limite de computadores (padrão 2). A chave aparece UMA vez — copie e envie.
- **Revogar / Reativar**, **limite de PCs**, **Nova chave** (a antiga deixa de valer), lista de **dispositivos** com
  **Desativar** (transferência), **histórico** de ativações e tentativas negadas.

## Comprador
1. Abre o plugin → tela de ativação → e-mail da compra + chave → **ATIVAR**.
2. Trocar de computador: no PC antigo, **LICENÇA → DESATIVAR LICENÇA** (libera a vaga). Se o PC antigo foi perdido,
   o administrador desativa o dispositivo no painel.

## Integração com vendas (preparada, depende de configuração externa)
- Endpoint `salesWebhook` (webhook com URL secreta). Deve ser chamado **somente pela plataforma de pagamento** após
  pagamento confirmado: `{ "event":"payment.confirmed", "status":"paid", "orderId":"...", "email":"...", "maxDevices":2 }`.
  Idempotente por `orderId`. E-mail/chave digitados pelo cliente nunca criam licença.
- **Pendente**: conectar a plataforma de vendas (mapear o formato real dela) e a integração de **E-mail** para enviar a
  chave automaticamente. Até lá a licença é criada e o administrador usa **Nova chave** no painel e envia manualmente.

## Testes
- Feito: verificação criptográfica — assinatura do servidor (WebCrypto) aceita pelo algoritmo do plugin e payload
  alterado rejeitado (`tests/license_signature_check.py`). Compilação TypeScript do servidor/painel OK.
- NÃO feito (precisa do servidor publicado + chaves + plugin compilado): ativação real, chave inválida, e-mail diferente,
  revogada, limite de PCs, transferência, offline, reconexão, persistência no FL Studio. Roteiro: execute cada caso pelo
  plugin e confira o resultado na seção Histórico do painel.
