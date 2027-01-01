const $ = id => document.getElementById(id);
function add(parent,tag,text = "") {
  const node = document.createElement(tag);
  node.textContent = text;
  parent.append(node);
  return node;
}

export function roadmap({api,run,message}) {
  const list = $("roadmap-list"), filter = $("roadmap-todo"), progress = $("roadmap-progress");

  function draw() {
    let total = 0, completed = 0;
    for (const panel of list.children) {
      const tasks = panel.querySelectorAll("input");
      const done = panel.querySelectorAll("input:checked").length;
      total += tasks.length;
      completed += done;
      const bar = panel.querySelector("progress");
      bar.max = tasks.length;
      bar.value = done;
      panel.querySelector("small").textContent = done + " / " + tasks.length;
      panel.hidden = filter.checked && done === tasks.length;
      for (const input of tasks) input.parentElement.hidden = filter.checked && input.checked;
      for (const topic of panel.querySelectorAll("section"))
        topic.hidden = !topic.querySelector("label:not([hidden])");
    }
    progress.max = total || 1;
    progress.value = completed;
    $("count").textContent = completed + " of " + total + " complete";
  }

  function group(name) {
    const panel = add(list,"details");
    const header = add(panel,"summary");
    add(header,"bdi",name);
    add(header,"progress").setAttribute("aria-label",name);
    add(header,"small");
    const topics = add(panel,"div");
    topics.className = "roadmap-topics";
    return topics;
  }

  async function load() {
    const rows = await api("/roadmap");
    const expanded = new Set([...list.querySelectorAll("details[open] bdi")].map(n => n.textContent));
    const first = !list.childElementCount;
    list.replaceChildren();
    const groups = new Map();
    for (const row of rows) {
      if (!groups.has(row.section)) {
        const parent = group(row.section);
        parent.parentElement.open = filter.checked || expanded.has(row.section);
        groups.set(row.section,{parent,topics:new Map()});
      }
      const {parent,topics} = groups.get(row.section);
      if (!topics.has(row.topic)) {
        const topic = add(parent,"section");
        add(topic,"h3",row.topic);
        topics.set(row.topic,topic);
      }
      const label = add(topics.get(row.topic),"label");
      const box = add(label,"input");
      box.type = "checkbox";
      box.checked = !!row.done;
      label.append(row.task);
      box.onchange = async () => {
        const done = box.checked;
        await run(async () => {
          try {
            const saved = await api("/roadmap","POST",{id:row.id,done,revision:row.revision});
            row.revision = saved.revision;
            row.done = done;
          } finally {
            box.checked = !!row.done;
            draw();
          }
          message("Saved.");
        });
        if (box.isConnected) (label.hidden ? filter : box).focus({preventScroll:true});
      };
    }
    if (first && list.firstChild) list.firstChild.open = true;
    draw();
    message(rows.length ? "" : "No roadmap tasks yet.");
  }

  function expand(open) {
    for (const panel of list.children) panel.open = open;
  }
  filter.onchange = () => { if (filter.checked) expand(true); draw(); };
  $("roadmap-expand").onclick = () => expand(true);
  $("roadmap-collapse").onclick = () => expand(false);
  $("roadmap-refresh").onclick = () => run(load);
  return {load,clear() {
    list.replaceChildren();
    filter.checked = false;
    progress.value = 0;
    $("roadmap").hidden = true;
  }};
}
