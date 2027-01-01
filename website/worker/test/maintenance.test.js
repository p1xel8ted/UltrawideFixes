import assert from "node:assert/strict";
import {test} from "node:test";
import {report, snapshotMetrics, compareMetrics} from "../src/maintenance.js";

const now = 1800000000;
const day = 86400;

test("digest excludes private details and distinguishes closures from disappearing reports", () => {
  const rows = [{page:"x",downloads:100,current:{version:"1",build:"22"},
    feedback:[{current:true,status:"broken",total:4,note:"secret"}]}];
  const issues = {checked:now,items:JSON.stringify([
    {id:"a",state:"closed",status:"new",title:"private"},
    {id:"b",status:"investigating"}, {id:"c",state:"open"}
  ])};
  const latest = snapshotMetrics(rows,issues,now);
  assert.doesNotMatch(JSON.stringify(latest),/private|secret/);
  assert.equal(compareMetrics(latest).closed,undefined);
  const old = {at:now-day,states:{a:true,b:false,missing:true},
    pages:{x:{downloads:75,version:"1",build:"22",partial:1,broken:1,working:0}}};
  const result = compareMetrics(latest,old);
  assert.deepEqual([result.open,result.opened,result.reopened,result.closed],[2,1,1,1]);
  assert.equal(result.pages[0].delta,2);
  assert.equal(result.pages[0].downloads,25);
  old.pages.x.downloads=200;
  old.pages.x.build="23";
  assert.equal(compareMetrics(latest,old).pages[0].delta,undefined);
  assert.equal(compareMetrics(latest,old).pages[0].downloads,undefined);
});

test("impact follows chains once, prefers direct edges and stops at cycles", () => {
  const nodes = {pack:["tail"], bridge:["pack"], second:["pack","bridge"], tail:["bridge","bridge","missing"]};
  const projects = {}, pages = {};
  for (const [id, deps] of Object.entries(nodes)) {
    projects[id] = {name:id, pages:[id]};
    pages[id] = {name:id,project:id,updated:date(id === "pack" ? 1 : 7),requirements:deps.map(page=>({page}))};
  }
  const rows = report({projects,pages},{},now);
  assert.equal(rows[0].impact,3);
  assert.deepEqual(rows[0].usedBy.map(item=>[item.page,item.via]),[
    ["bridge",[]],["second",[]],["tail",["bridge"]]
  ]);
  assert.deepEqual(rows[3].changed,[{page:"pack",name:"pack",via:["bridge"]}]);
});
const date = n => new Date((now - n * day) * 1000).toISOString();
const registry = {
  projects: {a: {name:"Game", steam:123, pages:["game","mod:g/1"]}, b:{name:"Pack", pages:["pack"]}},
  pages: {game:{updated:date(90)}, "mod:g/1":{updated:date(2),nexus:"url",requirements:[{page:"pack"}]},
    pack:{updated:date(1)}},
};
const feed = {buildAt:now, newsAt:now, posts:[3,4,5,6,90,91].map(n=>[now-day*n]), builds:[[now-day*6,123]]};

test("verification resets one release and counts subsequent changes", () => {
  const checks = new Map([["game",{released:date(90),version:date(90).slice(0,10),build:"123",checked:now-day}]]);
  const [game,mod] = report(registry,{123:feed},now,checks);
  assert.equal(game.queue,"Quiet");
  assert.equal(game.age,1);
  assert.equal(game.posts,0);
  assert.equal(game.builds,0);
  assert.equal(mod.changed.length,1);
  const next = report(registry,{123:{...feed,builds:[[now,124]],posts:[[now],...feed.posts]}},now,checks)[0];
  assert.equal(next.builds,1);
  assert.equal(next.posts,1);
  assert.equal(next.queue,"Changed");
  const released = structuredClone(registry);
  released.pages.game.updated = date(0);
  assert.equal(report(released,{123:feed},now,checks)[0].verified,undefined);
});

test("four updates after the baseline flag only the old listing", () => {
  const [game, mod, pack] = report(registry, {123:feed}, now);
  assert.equal(game.queue, "Review first");
  assert.equal(game.posts,4);
  assert.equal(game.builds,1);
  assert.equal(mod.posts,0);
  assert.equal(mod.queue,"Changed");
  assert.equal(mod.changed.length,1);
  assert.equal(pack.usedBy.length,1);
  assert.equal(pack.queue,"Unknown");
});
test("do not add build and news counts or interpret outages as quiet", () => {
  const queue = data => report(registry,{123:data},now)[0].queue;
  assert.equal(queue({...feed,posts:feed.posts.slice(1)}),"Changed");
  assert.equal(queue({}),"Unknown");
  assert.equal(queue({newsAt:now,buildAt:now}),"Quiet");
  assert.equal(queue({newsAt:now,buildAt:now,cutoff:now-day}),"Unknown");
  assert.equal(queue({newsAt:now-day*3,buildAt:now}),"Unknown");
});
