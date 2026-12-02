import assert from "node:assert/strict";
import { setTimeout as delay } from "node:timers/promises";

const port = Number(process.argv[2]);
assert(
  Number.isInteger(port) && port > 0 && port < 65536,
  "Expected local test WebView port",
);
let target;
for (let i = 0; i < 120 && !target; ++i) {
  try {
    const pages = await (
      await fetch("http://127.0.0.1:" + port + "/json/list")
    ).json();
    target = pages.find(
      (p) => p.url === "https://settings.snowtale.local/index.html",
    );
  } catch {}
  if (!target) await delay(100);
}
assert(target, "The installed settings page should be available");
const ws = new WebSocket(target.webSocketDebuggerUrl);
await new Promise((resolve, reject) => {
  ws.onopen = resolve;
  ws.onerror = reject;
});
const pending = new Map();
let serial = 0;
ws.onmessage = ({ data }) => {
  const m = JSON.parse(data);
  if (!m.id) return;
  const resolve = pending.get(m.id);
  pending.delete(m.id);
  resolve(m);
};
async function call(method, params) {
  const id = ++serial;
  const message = new Promise((r) => pending.set(id, r));
  ws.send(JSON.stringify({ id, method, params }));
  const { result, error } = await message;
  assert(!error, JSON.stringify(error));
  return result;
}
async function run(expression) {
  const r = await call("Runtime.evaluate", {
    expression,
    returnByValue: true,
    awaitPromise: true,
  });
  assert(!r.exceptionDetails, r.exceptionDetails?.exception?.description);
  return r.result.value;
}
async function until(expression) {
  for (let i = 0; i < 100; ++i) {
    if (await run(expression)) return;
    await delay(70);
  }
  assert.fail(expression);
}
const click = (selector) =>
  run("document.querySelector(" + JSON.stringify(selector) + ").click()");
const clickText = (selector, text) =>
  run(
    "[...document.querySelectorAll(" +
      JSON.stringify(selector) +
      ")].find(b=>b.textContent.trim()===" +
      JSON.stringify(text) +
      ").click()",
  );
const rect = (selector) =>
  run(
    "document.querySelector(" +
      JSON.stringify(selector) +
      ").getBoundingClientRect().toJSON()",
  );
const mouse = (type, x, y, down = false) =>
  call("Input.dispatchMouseEvent", {
    type,
    x,
    y,
    button: type === "mouseMoved" ? "none" : "left",
    buttons: down ? 1 : 0,
    clickCount: 1,
  });

try {
  await until(
    'document.querySelector("#main").getAttribute("aria-busy")==="false"',
  );
  await until('document.querySelector(".tile img")?.naturalWidth>0');
  await click("#quick");
  await until(
    'document.querySelector("dialog").open && document.querySelectorAll(".quick-list button").length>1',
  );
  await click(".dialog-close");
  await until('!document.querySelector("dialog").open');
  await clickText(".filters button", "节日");
  await click('.tile[aria-label="查看端午节"]');
  await until(
    'document.querySelector("#dialog-title")?.textContent==="端午节"',
  );
  if (await run('document.querySelector(".modalpad .primary").disabled'))
    await click(".dialog-close");
  else await click(".modalpad .primary");
  await until('document.querySelector(".hero strong").textContent==="端午节"');
  await until('!document.querySelector("dialog").open');
  await click(".sectionhead button");
  await until('document.querySelector(".sheet .handle")');
  await run(
    'Promise.all(document.querySelector("#surface").getAnimations().map(a=>a.finished))',
  );
  const handle = await rect(".handle");
  const x = handle.x + handle.width / 2,
    y = handle.y + handle.height / 2;
  await mouse("mousePressed", x, y, true);
  for (let k = 1; k <= 7; k++) {
    await mouse("mouseMoved", x, y - k * 15, true);
    await delay(12);
  }
  await mouse("mouseReleased", x, y - 105);
  await until(
    'Math.abs(document.querySelector("#surface").offsetHeight-innerHeight*.87)<3',
  );
  await click(".dialog-close");
  await until('!document.querySelector("dialog").open');
  await clickText("nav button", "伙伴");
  assert.deepEqual(
    await run('[...document.querySelectorAll(".setting .segment")].map(group => group.ariaLabel)'),
    ["白兔", "春燕", "熊猫", "狸花猫", "喜鹊"],
  );
  await clickText('[role=group][aria-label="狸花猫"] button', "3 只");
  await until('document.querySelector(\'[aria-label="狸花猫"] [aria-pressed="true"]\').textContent === "3 只"');
  await clickText("nav button", "天气");
  const plot = await rect(".plot");
  await mouse("mousePressed", plot.x + plot.width * 0.25, plot.y + 32, true);
  await mouse("mouseMoved", plot.x + plot.width * 0.74, plot.y + 30, true);
  await mouse("mouseReleased", plot.x + plot.width * 0.74, plot.y + 30);
  await until(
    'document.querySelector("[role=slider]").getAttribute("aria-valuenow")==="600"',
  );
  await clickText("nav button", "主题");
  await until(
    'document.querySelector(".weather-short strong").textContent==="600"',
  );
  await clickText("nav button", "通用");
  await clickText("[role=switch]", "省电模式");
  await until('document.documentElement.classList.contains("quiet")');
  await clickText("nav button", "主题");
  await until(
    'getComputedStyle(document.querySelector(".belt")).animationName==="none"',
  );
  console.log(
    "Settings WebView passed theme, modal, drawer gesture, magnetic chart, persisted quantity and reduced-motion checks.",
  );
} finally {
  ws.close();
}
