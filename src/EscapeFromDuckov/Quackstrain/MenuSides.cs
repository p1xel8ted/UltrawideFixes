namespace Quackstrain;

// The main menu uses a square 3D quad. Sample its artwork once, before the
// foreground, title and buttons are rendered, and follow the quad's parallax.
internal sealed class MenuSides : MonoBehaviour
{
    private readonly List<UnityEngine.Object> owned = new();
    private readonly List<Transform> sides = new();

    internal void Resize()
    {
        var aspect = Screen.width / (float)Math.Max(1, Screen.height);
        // At 25 degrees the backdrop spans 2.69 screen heights. Leave room for camera movement.
        var width = Mathf.Max(.25f, (aspect / 2.5f - 1) * .5f);
        if (aspect > 2.5f && sides.Count == 0)
        {
            var renderer = GetComponent<MeshRenderer>();
            var mesh = GetComponent<MeshFilter>();
            var source = renderer ? renderer.sharedMaterial : null;
            var art = source && source.HasProperty("_BaseMap") ? source.GetTexture("_BaseMap") : null;
            if (!art || !mesh || !mesh.sharedMesh)
            {
                Log("Menu background mesh or texture missing. Skipped mirrored sides.");
                return;
            }
            foreach (var sign in new[] { -1, 1 })
            {
                var side = new GameObject("Mirrored menu edge", typeof(MeshFilter), typeof(MeshRenderer));
                owned.Add(side);
                side.layer = gameObject.layer;
                side.transform.SetParent(transform, false);
                side.GetComponent<MeshFilter>().sharedMesh = mesh.sharedMesh;
                var material = new Material(source);
                owned.Add(material);
                var edge = Blur(art, sign < 0 ? .25f : 1f);
                owned.Add(edge);
                material.SetTexture("_BaseMap", edge);
                if (material.HasProperty("_MainTex")) { material.SetTexture("_MainTex", edge); }
                material.SetColor("_BaseColor", new Color(.85f, .85f, .85f, 1));
                side.GetComponent<MeshRenderer>().sharedMaterial = material;
                sides.Add(side.transform);
            }
            Log($"Mirrored and blurred both outer quarters of {art.name} ({art.width}x{art.height}).");
        }
        for (var i = 0; i < sides.Count; i++)
        {
            var side = sides[i];
            side.gameObject.SetActive(aspect > 2.5f);
            side.localScale = new Vector3(width, 1, 1);
            side.localPosition = new Vector3((i == 0 ? -.5f : .5f) * (1 + width), 0, 0);
        }
        Log($"Menu at {Screen.width}x{Screen.height} uses {(aspect > 2.5f ? "blurred edges" : "original artwork")}.");
    }

    private static RenderTexture Blur(Texture art, float start)
    {
        var previous = RenderTexture.active;
        var result = new RenderTexture(128, 512, 0) { wrapMode = TextureWrapMode.Clamp };
        var step = RenderTexture.GetTemporary(128, 512);
        try
        {
            Graphics.Blit(art, step, new Vector2(-.25f, 1), new Vector2(start, 0));
            foreach (var width in new[] { 64, 32, 16, 32, 64 })
            {
                var next = RenderTexture.GetTemporary(width, width * 4);
                step.filterMode = FilterMode.Bilinear;
                step.wrapMode = TextureWrapMode.Clamp;
                Graphics.Blit(step, next);
                RenderTexture.ReleaseTemporary(step);
                step = next;
            }
            Graphics.Blit(step, result);
            return result;
        }
        finally
        {
            RenderTexture.active = previous;
            RenderTexture.ReleaseTemporary(step);
        }
    }

    private void OnDestroy()
    {
        foreach (var item in owned)
        {
            if (item) { Destroy(item); }
        }
    }
}
