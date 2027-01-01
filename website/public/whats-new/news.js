const filters = document.getElementById("newsKind");
filters.hidden = false;
filters.onchange = () => {
  const kind = filters.querySelector("select").value;
  const following = filters.querySelector("input").checked;
  let found = false;
  for (const day of document.querySelectorAll("#newsStream section")) {
    for (const row of day.querySelectorAll("article"))
      row.hidden = !!((kind && row.dataset.kind !== kind) || (following && !row.hasAttribute("data-followed")));
    day.hidden = !day.querySelector("article:not([hidden])");
    found ||= !day.hidden;
  }
  document.getElementById("newsEmpty").hidden = found;
};
document.addEventListener("error", event => {
  if (event.target.tagName === "IMG") event.target.hidden = true;
},true);
filters.dispatchEvent(new Event("change"));
