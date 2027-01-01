function base64url(bytes) {
  return btoa(String.fromCharCode(...bytes)).replaceAll("+", "-").replaceAll("/", "_").replaceAll("=", "");
}

export async function signIn(client, back) {
  const state = crypto.randomUUID();
  const verifier = base64url(crypto.getRandomValues(new Uint8Array(32)));
  const hash = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(verifier));
  sessionStorage.setItem("uwf-github-login", JSON.stringify({ state, verifier, back, start: Date.now() }));
  const params = new URLSearchParams({
    client_id: client,
    redirect_uri: location.origin + "/",
    state,
    code_challenge: base64url(new Uint8Array(hash)),
    code_challenge_method: "S256",
  });
  location.assign("https://github.com/login/oauth/authorize?" + params);
}
