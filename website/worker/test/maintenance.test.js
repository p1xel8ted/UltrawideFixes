import assert from "node:assert/strict";
import {test} from "node:test";
import {report} from "../src/maintenance.js";

const now = 1800000000;
const day = 86400;
const date = n => new Date((now - n * day) * 1000).toISOString();
const registry = {
  projects: {a: {name:"Game", steam:123, pages:["game","mod:g/1"]}, b:{name:"Pack", pages:["pack"]}},
  pages: {game:{updated:date(90)}, "mod:g/1":{updated:date(2),nexus:"url",requirements:[{page:"pack"}]},
    pack:{updated:date(1)}},
};
const feed = {buildAt:now, newsAt:now, posts:[3,4,5,6,90,91].map(n=>[now-day*n]), builds:[[now-day*6,123]]};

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
