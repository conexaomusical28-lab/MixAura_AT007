# Verifica o mesmo algoritmo de LicenseManager::verifySignature (RSA PKCS#1 v1.5 / SHA-256).
# Uso: node tests/license_sign_sample.mjs > sig.json && python3 tests/license_signature_check.py sig.json
import json, hashlib, sys
d = json.load(open(sys.argv[1]))
def verify(data, sig, nhex, ehex='10001'):
    n, e, s = int(nhex, 16), int(ehex, 16), int(sig, 16)
    if s >= n: return False
    k = (len(nhex) + 1) // 2; di = "3031300d060960864801650304020105000420"
    exp = "0001" + "ff" * (k - 3 - len(di) // 2 - 32) + "00" + di + hashlib.sha256(data.encode()).hexdigest()
    return format(pow(s, e, n), 'x').zfill(k * 2) == exp
assert verify(d['payload'], d['sig'], d['n']), "assinatura valida rejeitada"
assert not verify(d['payload'].replace('a@b', 'x@b'), d['sig'], d['n']), "payload alterado aceito"
print("OK: assinatura valida aceita, payload alterado rejeitado")
