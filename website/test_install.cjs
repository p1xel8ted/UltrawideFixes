const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

const source = fs.readFileSync(__dirname + "/install.js", "utf8");
const {combinedRequirements: plan, compareVersions, installRules} =
  vm.runInNewContext(source + "\n;({combinedRequirements,compareVersions,installRules})");

function mod(domain,id,name,requirements = []) {
  return {domain,id,name,game:domain,page:"mod:" + domain + "/" + id,requirements};
}

test("indirect dependencies precede users and saved prerequisites appear only once", () => {
  const pack = mod("sunhaven",30,"Pack");
  const bundled = mod("sunhaven",31,"Keep Alive",[["Pack","",30]]);
  const first = mod("sunhaven",7,"UIScales",[["Keep Alive","",31],["Pack","",30]]);
  const all = [first,bundled,pack];
  const [group] = plan(all,all);
  assert.deepEqual([...group.items.keys()],[pack.page,bundled.page]);
  assert.equal(group.items.get(bundled.page).included,"Pack");
  assert.equal(group.items.get(pack.page).parents.size,2);
  assert.deepEqual([...group.final],[first]);
});

test("cycles stay within the affected game", () => {
  const a = mod("a",1,"A",[["B","",2]]);
  const b = mod("a",2,"B",[["A","",1]]);
  const c = mod("b",1,"C",[["B","",2]]);
  const groups = plan([a,c],[a,b,c]);
  assert.equal(groups[0].cycle,true);
  assert.equal(groups[1].cycle,false);
  assert.equal(groups[1].items.size,1);
});

test("version checks compare numeric components and reject ambiguous inputs", () => {
  assert.equal(compareVersions("18.10.0","18.4.1"),1);
  assert.equal(compareVersions("v0.3.1.0","0.3.1"),0);
  assert.equal(compareVersions("0.3","0.3.1"),-1);
  for (const value of ["","0.3.1-rc1","BE-668","latest","1..2"])
    assert.equal(compareVersions(value,"0.3.1"),null);
});

test("use the strictest published minimum and detect a too-old catalogue version", () => {
  const pack = {...mod("test",1,"Pack"), version:"1.1.0"};
  const a = mod("test",2,"A",[["Pack","",1]]);
  const b = mod("test",3,"B",[["Pack","",1]]);
  installRules[a.page] = {minimum:{Pack:"1.0"}};
  installRules[b.page] = {minimum:{Pack:"1.2"}};
  const [group] = plan([a,b],[a,b,pack]);
  assert.equal(group.items.get(pack.page).minimum,"1.2");
  assert.equal(group.warnings.get(pack.page).minimum,"1.2");
});

test("Rebirth and Trait Control retain shared version constraints and incompatibilities", () => {
  const manager = ["BepInEx Configuration Manager","",null];
  const a = mod("cultofthelamb",8,"Rebirth",[manager,["COTL API","",null]]);
  const b = mod("cultofthelamb",58,"Trait Control",[manager]);
  const [group] = plan([a,b],[a,b]);
  assert.equal(group.items.get("bepinex configuration manager").minimum,"18.4.1");
  assert.equal(group.items.get("cotl api").minimum,"0.3.1");
  assert.equal(group.warnings.get(b.page).conflict,"Nothing Negative");
});
