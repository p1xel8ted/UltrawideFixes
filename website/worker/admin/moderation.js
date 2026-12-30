const $ = (id) => document.getElementById(id);
const statuses = ["Pending", "Requested", "Planned", "In progress", "Declined", "Closed"];
const active = ["Requested", "Planned", "In progress"];
let token = "";
let requests = [];
let pending;

function message(text, error = false) {
  $("message").textContent = text;
  $("message").classList.toggle("error", error);
}

function clearPreview() {
  if ($("image").src) URL.revokeObjectURL($("image").src);
  $("image").removeAttribute("src");
  $("caption").textContent = "";
}

function clearConfirmation() {
  $("target").replaceChildren();
  $("prompt").textContent = "";
  $("proceed").onclick = null;
}

function signOut() {
  pending?.abort();
  pending = null;
  token = "";
  requests = [];
  $("viewer").close();
  clearPreview();
  $("confirm").close();
  clearConfirmation();
  $("requests").replaceChildren();
  $("count").textContent = $("search").value = $("filter").value = $("token").value = "";
  $("logout").hidden = $("filters").hidden = true;
  $("login").hidden = false;
  busy(false);
  message("");
  $("token").focus();
}

function busy(value) {
  $("login").inert = $("requests").inert = $("filters").inert = value;
}

async function run(task) {
  if (pending) return;
  const controller = new AbortController();
  pending = controller;
  busy(true);
  message("Loading…");
  try {
    await task();
  } catch (error) {
    if (controller.signal.aborted) return;
    if (!$("login").hidden && error.status !== 401 && error.status !== 403) {
      message(error.message, true);
    } else {
      signOut();
      message(error.message, true);
    }
  } finally {
    if (pending === controller) {
      pending = null;
      busy(false);
    }
  }
}

async function api(path = "", method = "GET", body) {
  const { signal } = pending;
  const headers = { Authorization: "Bearer " + token };
  if (body) headers["Content-Type"] = "application/json";
  const response = await fetch("/admin/requests" + path, {
    method, headers, signal, body: JSON.stringify(body), cache: "no-store", redirect: "error",
  });
  if (!response.ok) {
    const data = await response.json().catch(() => ({}));
    const error = new Error(data.error || "Could not load requests. Please try again.");
    error.status = response.status;
    throw error;
  }
  const data = path.endsWith("/screenshot") ? await response.blob() : await response.json();
  signal.throwIfAborted();
  return data;
}

async function refresh(note = "") {
  requests = await api();
  $("login").hidden = true;
  $("logout").hidden = $("filters").hidden = false;
  render(note);
}

function change(item, body) {
  run(async () => {
    await api("/" + item.id, body ? "PATCH" : "DELETE", body);
    // A successful change must not leave stale actions available if the refresh fails.
    requests = [];
    $("requests").replaceChildren();
    $("count").textContent = "";
    await refresh(body ? "Request updated." : "Request deleted.");
  }).then(() => {
    if (!$("filters").hidden) $("search").focus();
  });
}

function confirmAction(item, targets) {
  const merge = !!targets;
  $("prompt").textContent = (merge ? "Merge " : "Delete ") + item.name + "?";
  $("warning").textContent = merge
    ? "Unique votes move to the selected game. This report and its screenshot are permanently deleted."
    : "This permanently deletes the request, its votes and its screenshot.";
  $("target").hidden = !merge;
  if (merge) {
    $("target").add(new Option("Choose a game", ""));
    for (const game of targets) $("target").add(new Option(game.name + " (#" + game.id + ")", game.id));
  }
  $("proceed").textContent = merge ? "Merge" : "Delete";
  $("proceed").disabled = merge;
  $("proceed").onclick = () => {
    const body = merge ? { mergeInto: Number($("target").value) } : undefined;
    $("confirm").close();
    change(item, body);
  };
  $("confirm").showModal();
}

async function preview(item) {
  const blob = await api("/" + item.id + "/screenshot");
  if (blob.type !== "image/jpeg") throw new Error("Unsupported screenshot format.");
  $("caption").textContent = item.name;
  $("image").src = URL.createObjectURL(blob);
  $("viewer").showModal();
  message("");
}

function row(item) {
  const details = $("row").content.firstElementChild.cloneNode(true);
  const find = (selector) => details.querySelector(selector);
  find("summary bdi").textContent = item.name;
  find(".votes").textContent = item.votes.toLocaleString() + (item.votes === 1 ? " vote" : " votes");
  find(".status").textContent = item.status;
  find(".status").classList.toggle("pending", item.status === "Pending");
  find(".resolution").textContent = item.resolution;
  find(".anti-cheat").textContent = "Anti-cheat · " + (item.antiCheat ?? "Not asked");
  find(".problem").textContent = item.problem;
  find(".fixes").hidden = !item.fixes;
  find(".fixes p").textContent = item.fixes;
  find("time").dateTime = item.createdAt;
  find("time").textContent = new Date(item.createdAt).toLocaleDateString();
  if (URL.canParse(item.store)) {
    const url = new URL(item.store);
    if (url.protocol === "https:" && !url.username && !url.password) {
      find("a").href = url.href;
      find("a").textContent = url.hostname;
    }
  }
  find(".preview").hidden = !item.screenshot;
  find(".preview").onclick = () => run(() => preview(item));
  const status = find("select");
  for (const value of statuses) status.add(new Option(value));
  status.value = item.status === "Pending" ? "Requested" : item.status;
  status.onchange = () => {
    find(".save").disabled = status.value === item.status;
    find(".save").textContent = item.status === "Pending" && status.value === "Requested" ? "Approve" : "Save status";
  };
  status.onchange();
  find(".save").onclick = () => change(item, { status: status.value });
  find(".remove").onclick = () => confirmAction(item);
  find(".merge").onclick = () => {
    const targets = requests.filter((other) => other.id !== item.id && active.includes(other.status));
    if (targets.length) confirmAction(item, targets);
    else message("Approve another game first to merge this request into it.");
  };
  return details;
}

function render(note = "") {
  const query = $("search").value.trim().toLowerCase();
  const status = $("filter").value;
  const matches = requests.filter((item) =>
    (!status || item.status === status) && item.name.toLowerCase().includes(query));
  $("count").textContent = matches.length;
  $("requests").replaceChildren(...matches.map(row));
  message(note || (matches.length ? "" : requests.length ? "No matching requests." : "No requests yet."));
}

for (const status of statuses) $("filter").add(new Option(status));
$("filter").onchange = $("search").oninput = () => render();
$("refresh").onclick = () => run(() => refresh());
$("login").onsubmit = async (event) => {
  event.preventDefault();
  token = $("token").value.trim();
  $("token").value = "";
  await run(() => refresh());
  if (!$("filters").hidden) $("search").focus();
};
$("logout").onclick = signOut;
window.addEventListener("pagehide", signOut);
$("target").onchange = () => { $("proceed").disabled = !$("target").value; };
$("cancel").onclick = () => $("confirm").close();
$("confirm").onclose = clearConfirmation;
$("viewer").onclose = clearPreview;
$("close").onclick = () => $("viewer").close();
$("image").onerror = () => {
  $("viewer").close();
  message("Could not display the screenshot.", true);
};
