const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

const source = fs.readFileSync(__dirname + "/install.js", "utf8");
const guide = fs.readFileSync(__dirname + "/guide.js", "utf8");
const {guidePackages,guideWarnings,guideDifficulty} = vm.runInNewContext(
  guide + "\n({guidePackages,guideWarnings,guideDifficulty})",
  {$:()=>({}),document:{addEventListener(){}},guideInfo:{}}
);

test("store, OS and loader filters preserve only applicable variants", () => {
  const files = ["Windows-GamePass","WindowsProton-Steam","MacOS"].map(name=>({name}));
  assert.deepEqual(guidePackages(files,"steam","deck"),[files[1]]);
  assert.deepEqual(guidePackages(files,"xbox","windows"),[files[0]]);
  assert.deepEqual(guidePackages(files,"","mac"),[files[2]]);
  assert.deepEqual(guidePackages(files,"gog","windows"),[]);
  const builds = [{name:"GOG.Mono.7z"},{name:"SteamEpic.Il2CPP.zip"}];
  assert.deepEqual(guidePackages(builds,"epic",""),[builds[1]]);
  const loaders = [{name:"_BepInEx.7z"},{name:"_MelonLoader.7z"}];
  assert.deepEqual(guidePackages(loaders,"","","MelonLoader"),[loaders[1]]);
  assert.deepEqual(guidePackages([{name:"generic.zip"}],"steam",""),[{name:"generic.zip"}]);
});

test("replacement warnings stay scoped to the documented pack and fix", () => {
  const group = {items:new Map([["mod:sunhaven/30",{}]]),final:[]};
  assert.match(guideWarnings("mod:sunhaven/31",group)[0][1],/Vortex/);
  assert.equal(guideWarnings("mod:sunhaven/31").length,0);
  assert.match(guideWarnings("VampireSurvivors")[0][1],/794/);
  assert.equal(guideWarnings("NineSols").length,0);
});

test("difficulty distinguishes simple, multi-package, mixed-loader and retired releases", () => {
  const data = {info:{loader:"ASI"},files:[{}],alerts:[]};
  assert.equal(guideDifficulty(data),"Easy");
  data.files.push({});
  assert.equal(guideDifficulty(data),"Moderate");
  data.info.loader = "BepInEx 6 / MelonLoader";
  assert.equal(guideDifficulty(data),"Advanced");
  data.info.status = "deprecated";
  assert.equal(guideDifficulty(data),"Retired");
});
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

test("saved bundle members are explained without another install step", () => {
  const pack = mod("sunhaven",30,"Pack");
  const member = mod("sunhaven",31,"Keep Alive",[["Pack","",30]]);
  const other = mod("sunhaven",9,"Other");
  for (const selection of [[member],[member,pack],[member,pack,other]]) {
    const [group] = plan(selection,[member,pack,other]);
    assert.deepEqual([...group.items.keys()],[pack.page]);
    assert.deepEqual([...group.final],selection.filter(m => m === other));
    assert.equal(group.bundled.get(member),pack.name);
  }
  assert.deepEqual([...plan([pack],[pack])[0].final],[pack]);
});

test("store labels exclude game title fragments", () => {
  const file = {name:"01.GestaltSteamCinder_v0.1.3_BepInEx.7z"};
  assert.deepEqual(guidePackages([file],"gog","windows","BepInEx 5"),[file]);
  assert.deepEqual(guidePackages([{name:"EpicQuest_Steam_Win.zip"}],"epic","windows"),[]);
});

test("guide retains nested steps, common instructions and recovery warnings", () => {
  const notes = {children:[]};
  const sections = vm.runInNewContext(guide + "\nguideNodes",
    {notes,$:()=>({}),document:{addEventListener(){}}});
  const h = (id,level=2) => ({tagName:"H"+level,id:"release-"+id,textContent:id});
  const p = textContent => ({tagName:"P",textContent});
  const read = (os,help=false) => Array.from(sections(os,"ASI",help),n=>n.textContent);
  notes.children = [h("installation"),p("Extract beside game.exe"),p("Keep a backup"),
    h("windows",3),h("configuration",4),p("Merge override.cfg"),h("macos",3),p("Use game.app"),
    h("warnings"),p("Restore originals"),h("changes"),p("Unrelated")];
  assert.deepEqual(read("windows"),["installation","Extract beside game.exe","Keep a backup",
    "windows","configuration","Merge override.cfg","warnings","Restore originals"]);
  assert.deepEqual(read("mac"),["installation","Keep a backup","macos","Use game.app","warnings","Restore originals"]);
  assert.deepEqual(read("windows",true),["warnings","Restore originals"]);
  notes.children = [h("game",1),p("Copy override.cfg beside game.exe. Merge existing settings."),p("Features")];
  assert.deepEqual(read("windows"),[notes.children[1].textContent]);
});
