import assert from "node:assert/strict";
import {test} from "node:test";
import {priority,comparePriority} from "../admin/priority.js";
import {combine} from "../admin/inbox.js";

const base = {page:"Game",name:"Game",queue:"Quiet",age:1,posts:0,builds:0,changed:[],usedBy:[]};
const rank = (values,entries=[]) => priority({...base,...values},entries);
const open = {page:"Game",open:true};

test("reach and age alone never create work and incomplete history stays unknown", () => {
  const popular = {downloads:2000000,age:500,usedBy:[1,2,3,4]};
  assert.equal(rank(popular).score,0);
  assert.equal(rank({...popular,queue:"Unknown"}).queue,"Unknown");
  assert.equal(rank({...popular,posts:1}).score,18);
  assert.equal(rank({queue:"Inactive",posts:100},[open]).score,0);
});

test("Steam signals overlap, and the 90-day rule survives even with no popularity", () => {
  const old = rank({age:90,posts:4,builds:4});
  assert.equal(old.score,19);
  assert.equal(old.queue,"Review first");
  assert.equal(rank({age:89,posts:4,builds:4}).queue,"Changed");
  assert.equal(rank({age:90,posts:3,builds:3}).queue,"Changed");
});

test("active player problems outrank ordinary update churn without double counting the inbox", () => {
  const feedback = [{current:true,status:"broken",total:1},{current:false,status:"partial",total:40},
    {current:true,status:"working",total:4}];
  const broken = rank({feedback},[{...open,players:true}]);
  assert.equal(broken.score,36);
  assert.equal(broken.queue,"Review first");
  assert.ok(comparePriority({...base,...broken},{...base,...rank({posts:7,age:360,downloads:90000})}) < 0);
  assert.equal(rank({feedback:feedback.slice(1)}).score,0);
  assert.equal(rank({feedback:[{current:true,status:"partial",total:1}]}).queue,"Review first");
});

test("linked issues count once, use GitHub state and stay scoped to their listing", () => {
  const linked = {id:"n:1",nexus:"1",github:"Game-Mods#2",page:"Game",status:"new",state:"open"};
  const score = () => rank({},combine({items:[linked,{...linked,page:"Other"}]},[],[],String)).score;
  assert.equal(score(),14);
  linked.state = "closed";
  assert.equal(score(),0);
  assert.equal(rank({age:null,queue:"Unknown"},[open,open,open]).queue,"Review first");
});

test("all factors together cap at 100 and the displayed components add up", () => {
  const result = rank({age:1200,posts:180,builds:170,downloads:9000000,usedBy:[1,2,3,4],
    changed:[1,2,3],feedback:[{current:true,status:"broken",total:55}]},Array(60).fill(open));
  assert.equal(result.score,100);
  assert.deepEqual(result.factors.map(f => f.points),[40,24,16,6,6,5,3]);
});
