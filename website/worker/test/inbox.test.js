import test from "node:test";
import assert from "node:assert/strict";
import { combine } from "../admin/inbox.js";

test("linked issues follow GitHub, preserve mismatches and return after changes", () => {
  const item = {id:"n:7",nexus:"7",status:"new",state:"closed",github:"Game-Mods#1",page:"mod:game/1"};
  const snapshot = {items:[item],reviews:{}};
  const load = () => combine(snapshot,[],[],String)[0];
  assert.equal(load().open,false);
  assert.equal(load().different,true);
  snapshot.reviews[item.id] = load().revision;
  assert.equal(load().reviewed,true);
  item.state = "open";
  assert.equal(load().reviewed,false);
  assert.equal(load().open,true);
  assert.equal(load().different,false);
});

test("only current player problems enter the active queue", () => {
  const row = {page:"Game",feedback:[{status:"working",total:9,current:true}]};
  const load = () => combine(null,[row],[],()=> "Game");
  assert.deepEqual(load(),[]);
  row.feedback.push({status:"broken",total:2,current:false});
  assert.equal(load()[0].open,false);
  row.feedback.push({status:"partial",total:1,current:true});
  assert.equal(load()[0].heading,"1 partial");
  assert.equal(load()[0].open,true);
});
