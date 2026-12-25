// Exercise the offline selector without opening a browser or touching game data.
const {readFileSync} = require("node:fs")
const {join} = require("node:path")
const {runInNewContext} = require("node:vm")
const assert = require("node:assert/strict")
const read = path => readFileSync(join(__dirname, "..", path), "utf8")
const html = read("动作选择.html")
const catalog = read("scripts/lib/lw_catalog.luau").split(/\nfamily\("/).slice(1)
const expected = catalog.map(block => [block.split('"')[0],
    ...Array.from(block.matchAll(/\{"([^"]+)",0x/g), m => m[1]).filter(x=>!/(抽烟|手机|卷烟)/.test(x))])
const element = tag => ({
    tag, children: [], value: "",
    replaceChildren() { this.children = [] },
    append(child) { this.children.push(child) },
    setAttribute(k,v) { this[k] = v },
})
const ids = Object.fromEntries(Array.from(html.matchAll(/\bid="(\w+)"/g), m => [m[1], element(m[1])]))
const document = { getElementById: id => ids[id], createElement: element }
const data = runInNewContext(html.split("<script>")[1].split("</script>")[0] + "\nJSON.stringify(data)", {document})
assert.deepEqual(JSON.parse(data), expected)
const sections = () => ids.groups.children.filter(c => c.tag === "section")
assert.equal(sections().length, 51)
assert.equal(expected.reduce((n,row) => n+row.length-1,0), 98)
assert.doesNotMatch(html, /汽车侧面|摩托车侧面|靠车/)
const click = i => sections()[0].children[0].children[i].onclick()
click(2)
click(0)
click(1)
assert.match(ids.count.textContent, /已选两项/)
assert.match(ids.out.value, /长椅　U 看地图　O 坐下/)
click(2)
assert.match(ids.out.value, /长椅　U 坐下/)
ids.filter.onclick()
assert.equal(sections().length, 1)
ids.q.value = "汽车"
ids.q.oninput()
assert.equal(sections().length, 0)
ids.q.value = "长椅"
ids.q.oninput()
assert.equal(sections().length, 1)
assert.match(ids.out.value, /长椅/)
console.log("Selector PASS · 51 categories / 98 actions")
const bindings = read("scripts/lib/lw_choices.luau")

const selected = Array.from(bindings.matchAll(/\["([^"]+)"\]=\{("[^}]+")\}/g), m =>
    [m[1], ...JSON.parse("["+m[2]+"]").slice(1)])
const allRows = JSON.parse(data)
const keep = allRows.filter(([name]) => !["锻炼","瑜伽","栏杆拉伸","记录","清洁","街边"].includes(name))
assert.deepEqual(selected.map(r=>r[0]),keep.map(r=>r[0]))
for (const [family,first,second] of selected) {
    const row=allRows.find(r => r[0]===family)
    assert.equal(first, family==="遮阳床左侧" ? "右侧卧" : family==="遮阳床右侧" ? "左侧卧" : row[1])
    assert.equal(second, family==="椅子" ? "打盹" : undefined)
    assert.doesNotMatch(first, /抽烟|手机|卷烟/)
}
console.log("Bindings PASS · 45 categories / 46 actions")
