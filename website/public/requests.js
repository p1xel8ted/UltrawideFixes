const $ = (id) => document.getElementById(id);
const { api, sitekey } = $("requestPanel").dataset;
const form = $("gameForm");
const proposal = $("proposal");
const voteCheck = $("voteCheck");
const votes = new Set();
let voter;
let turnstileReady;

function remember(id, voted) {
  if (voted) votes.add(id);
  else votes.delete(id);
  try {
    localStorage.setItem("uwf-votes", JSON.stringify([...votes]));
  } catch {
    // The current tab can still track votes without persistent storage.
  }
}

async function send(path, body) {
  let response;
  try {
    response = await fetch(api + "/requests" + path, {
      method: body ? "POST" : "GET",
      headers: typeof body === "string" ? { "Content-Type": "application/json" } : {},
      body,
      signal: AbortSignal.timeout(15000),
    });
  } catch {
    throw new Error("Couldn’t reach the request service. Try again later.");
  }
  const result = await response.json().catch(() => null);
  if (!response.ok || !result) throw new Error(result?.error || "The request service is unavailable.");
  return result;
}

function loadTurnstile() {
  if (window.turnstile) return Promise.resolve(window.turnstile);
  return new Promise((resolve, reject) => {
    const script = document.createElement("script");
    script.src = "https://challenges.cloudflare.com/turnstile/v0/api.js?render=explicit";
    const failed = () => {
      clearTimeout(timer);
      script.remove();
      turnstileReady = null;
      reject(new Error("Couldn’t load Cloudflare verification. Check your connection or content blocker."));
    };
    const timer = setTimeout(failed, 15000);
    script.onload = () => {
      clearTimeout(timer);
      resolve(window.turnstile);
    };
    script.onerror = failed;
    document.head.append(script);
  });
}

// Render only after the visitor chooses to submit or vote. Tokens are single use.
async function verify(dialog, container, action) {
  turnstileReady ??= loadTurnstile();
  const widget = await turnstileReady;
  if (!dialog.open) throw new Error("Cancelled.");
  let id;
  let cancel;
  try {
    return await new Promise((resolve, reject) => {
      cancel = () => reject(new Error("Cancelled."));
      dialog.addEventListener("close", cancel, { once: true });
      id = widget.render(container, {
        sitekey, action, theme: "dark",
        size: container.clientWidth < 300 ? "compact" : "normal",
        callback: resolve,
        "error-callback": () => {
          reject(new Error("Verification failed. Please try again."));
          return true;
        },
        "timeout-callback": () => reject(new Error("Verification timed out. Please try again.")),
      });
      container.scrollIntoView({ block: "nearest" });
    });
  } finally {
    dialog.removeEventListener("close", cancel);
    if (id !== undefined) widget.remove(id);
  }
}

async function screenshot(file) {
  if (!["image/png", "image/jpeg", "image/webp"].includes(file.type) || file.size > 25000000) {
    throw new Error("Choose a PNG, JPEG or WebP under 25 MB.");
  }
  const image = await createImageBitmap(file).catch(() => null);
  if (!image) throw new Error("Couldn’t read that image. Choose a different screenshot.");
  try {
    const canvas = document.createElement("canvas");
    for (const size of [2560, 1920, 1280, 960]) {
      const scale = Math.min(1, size / Math.max(image.width, image.height));
      canvas.width = Math.max(1, Math.round(image.width * scale));
      canvas.height = Math.max(1, Math.round(image.height * scale));
      canvas.getContext("2d").drawImage(image, 0, 0, canvas.width, canvas.height);
      const blob = await new Promise((done) => canvas.toBlob(done, "image/jpeg", 0.84));
      if (blob && blob.size <= 1000000) return blob;
    }
    throw new Error("Couldn’t compress the screenshot. Choose a smaller image.");
  } finally {
    image.close();
  }
}

export async function connect(games, normalize, all, redraw) {
  const { requests: items, uploads } = await send("");
  if (!Array.isArray(items)) throw new Error("No list available.");
  voter = crypto.randomUUID();
  try {
    voter = localStorage.getItem("uwf-voter") || voter;
    localStorage.setItem("uwf-voter", voter);
    for (const id of JSON.parse(localStorage.getItem("uwf-votes") || "[]")) votes.add(id);
  } catch {
    // Storage may be disabled.
  }
  for (const id of ["newRequest", "requestGame", "suggest"]) {
    const link = $(id);
    link.textContent = "Request a game";
    link.setAttribute("aria-haspopup", "dialog");
  }
  $("dismissRequest").onclick = () => proposal.close();
  $("dismissVote").onclick = () => voteCheck.close();
  $("uploadField").hidden = !uploads;
  $("screenshot").onchange = () => {
    $("removeImage").hidden = !$("screenshot").files.length;
  };
  $("removeImage").onclick = () => {
    $("screenshot").value = "";
    $("removeImage").hidden = true;
    $("screenshot").focus();
  };
  const name = form.elements.namedItem("name");
  const resolution = form.elements.namedItem("resolution");
  const custom = $("customResolution");
  const details = form.elements.namedItem("problem");
  function updateResolution() {
    $("customField").hidden = custom.disabled = resolution.value !== "custom";
  }
  resolution.onchange = updateResolution;
  $("issues").onchange = details.oninput = () => details.setCustomValidity("");
  const submit = $("sendRequest");
  function open(url, title) {
    form.reset();
    updateResolution();
    details.setCustomValidity("");
    $("removeImage").hidden = true;
    name.value = title.slice(0, name.maxLength);
    $("githubFallback").href = url;
    $("githubFallback").hidden = true;
    $("submitted").hidden = true;
    $("formError").textContent = "";
    form.hidden = false;
    proposal.showModal();
    proposal.scrollTop = 0;
  }

  form.onsubmit = async (event) => {
    event.preventDefault();
    if (submit.disabled) return;
    $("formError").textContent = "";
    $("githubFallback").hidden = true;
    const term = normalize(name.value);
    if (games.some((game) => normalize(game.name) === term || normalize(game.tag) === term)) {
      $("formError").textContent = "This game is already in the library.";
      name.focus();
      return;
    }
    if (all().some((game) => normalize(game.name) === term)) {
      $("formError").textContent = "This game is already on the Requests tab. You can vote for it there.";
      name.focus();
      return;
    }
    // Keep the selections and the player's own words together in the moderation report.
    const issues = Array.from($("issues").querySelectorAll(":checked"), (box) => "• " + box.labels[0].textContent.trim());
    const report = [issues.join("\n"), details.value.trim()].filter(Boolean).join("\n\n");
    // Multipart form data uses CRLF for each line break. The Worker counts both characters.
    const length = report.replaceAll("\n", "\r\n").length;
    if (!report || length > details.maxLength) {
      details.setCustomValidity(report
        ? "Shorten the details or select fewer issues to fit the 3,000 character limit."
        : "Select an issue or describe what goes wrong.");
      details.reportValidity();
      return;
    }
    const data = new FormData(form);
    data.set("problem", report);
    if (!custom.disabled) data.set("resolution", custom.value.trim());
    submit.disabled = true;
    submit.textContent = "Verifying…";
    try {
      const file = $("screenshot").files[0];
      if (uploads && file) data.set("screenshot", await screenshot(file), "screenshot.jpg");
      data.set("voter", voter);
      data.set("token", await verify(proposal, $("formCheck"), "request"));
      submit.textContent = "Sending…";
      const result = await send("", data);
      remember(result.id, true);
      form.hidden = true;
      $("submitted").hidden = false;
      $("submitted").textContent = data.get("name") + " was submitted for review. Your vote is included.";
      $("dismissRequest").focus();
    } catch (error) {
      $("formError").textContent = error.message;
      $("githubFallback").hidden = !/unavailable|reach|verification/i.test(error.message);
    } finally {
      submit.disabled = false;
      submit.textContent = "Submit request";
    }
  };

  function bindVote(button, request) {
    if (request.status === "Declined") return;
    const voted = votes.has(request.id);
    button.hidden = false;
    button.dataset.id = request.id;
    button.textContent = voted ? "Voted" : "Vote";
    button.setAttribute("aria-pressed", voted);
    button.setAttribute("aria-label", (voted ? "Remove vote for " : "Vote for ") + request.name);
    button.onclick = async () => {
      $("voteError").textContent = "";
      $("voteTitle").textContent = "Verifying your vote";
      voteCheck.showModal();
      try {
        const token = await verify(voteCheck, $("voteWidget"), "vote");
        const result = await send("/" + request.id + "/vote", JSON.stringify({ voter, token, voted: !voted }));
        remember(request.id, result.voted);
        request.votes = result.votes;
        voteCheck.close();
        redraw();
        document.querySelector('.vote[data-id="' + request.id + '"]')?.focus({ preventScroll: true });
      } catch (error) {
        $("voteTitle").textContent = "Vote not saved";
        $("voteError").textContent = error.message;
      }
    };
  }
  return { items, bindVote, open };
}
