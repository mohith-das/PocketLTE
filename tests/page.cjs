// SPDX-License-Identifier: AGPL-3.0-or-later
// Execute the checked-in client with a small DOM stand-in and real local HTTP.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const origin=process.argv[2];
assert.match(origin,/^http:\/\/127\.0\.0\.1:\d+$/);
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
const code=html.split('<script>')[1].split('</script>')[0];
function element(){return {children:[],append(k){this.children.push(k)},replaceChildren(){this.children=[]}}}
const nodes=Object.fromEntries([...html.matchAll(/id="([^"]+)"/g)].map(m=>[m[1], element()]));
const document={getElementById:key=>nodes[key],createElement:element};
let calls=0;
async function request(url,options){
  assert.equal(url,'/echo');
  calls++;
  return fetch(origin+url,options);
}
vm.runInNewContext(code,{document,performance,setTimeout,clearTimeout,AbortController,fetch:request});
(async()=>{
  assert.equal(calls,0);
  await nodes.start.onclick();
  assert.equal(calls,18);
  assert.equal(nodes.replies.textContent,18);
  assert.equal(nodes.bytes.textContent,864);
  assert.equal(nodes.rows.children.length,5);
  assert.equal(nodes.state.textContent,'Complete');
  const pending=nodes.start.onclick();
  nodes.stop.onclick();
  await pending;
  assert.equal(nodes.state.textContent,'Stopped');
  assert.equal(nodes.start.disabled,false);
  assert.equal(nodes.missed.textContent,0);
  assert.equal(calls,19);
  console.log('PASS loopback page logic: 18/18 matching replies, 864 payload bytes, Stop cancels');
})().catch(e=>{console.error(e);process.exitCode=1});
