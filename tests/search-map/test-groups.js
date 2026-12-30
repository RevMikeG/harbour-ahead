// Optional host-side test of the exact QML JavaScript helper; no Qt or npm needed.
"use strict";
const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const source = fs.readFileSync(path.join(__dirname, "../../qml/map/SearchResultGroups.js"), "utf8");
const context = vm.createContext({});
vm.runInContext(source.replace(/^\.pragma library\s*/, ""), context);
const group = places => JSON.parse(JSON.stringify(context.group(places)));

const first = {title: "First", lat: 53.55, lng: 10};
const second = {title: "Second", lat: 53.57, lng: 10.01};
const same = {title: "Same position", lat: 53.55, lng: 10};
assert.deepStrictEqual(group([first, second, same]), [
    {lat: first.lat, lng: first.lng, places: [first, same]},
    {lat: second.lat, lng: second.lng, places: [second]}
]);
assert.deepStrictEqual(group([first]), [{lat: first.lat, lng: first.lng, places: [first]}]);
assert.deepStrictEqual(group([null, {}, {lat: null, lng: 10},
    {lat: "53", lng: 10}, {lat: Infinity, lng: 10}, {lat: 0, lng: NaN},
    {lat: 86, lng: 10}, {lat: 0, lng: 181}]), []);
assert.deepStrictEqual(group([]), []);
assert.deepStrictEqual(group([{title:"Equator", lat:0, lng:0}]),
    [{lat:0, lng:0, places:[{title:"Equator", lat:0, lng:0}]}]);
const twenty = Array.from({length:20}, (_, i) => ({title:String(i), lat:53.55, lng:10+i/1000}));
assert.strictEqual(group(twenty).length, 20);
assert.strictEqual(group(twenty.concat(twenty))[19].places.length, 2);
console.log("PASS: result grouping, duplicates, invalid positions, empty and single results, 20 locations");
