const kp = await crypto.subtle.generateKey({name:'RSASSA-PKCS1-v1_5',modulusLength:3072,publicExponent:new Uint8Array([1,0,1]),hash:'SHA-256'},true,['sign','verify']);
const jwk = await crypto.subtle.exportKey('jwk', kp.publicKey);
const hex = b=>[...new Uint8Array(b)].map(x=>x.toString(16).padStart(2,'0')).join('');
const n = Buffer.from(jwk.n,'base64url').toString('hex');
const payload = JSON.stringify({v:1,lic:'abc',email:'a@b.com',dev:'f'.repeat(64),iat:1,chk:2,exp:3});
const sig = hex(await crypto.subtle.sign('RSASSA-PKCS1-v1_5', kp.privateKey, new TextEncoder().encode(payload)));
console.log(JSON.stringify({n,sig,payload}));
