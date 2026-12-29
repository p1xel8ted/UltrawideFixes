namespace YesYourGrace;

// Extend only the decorative part of the resource panel. Inventory slots, buttons
// and their click targets all stay in the original 640 x 134 rectangle.
internal sealed class PanelTrim : BaseMeshEffect
{
    public override void ModifyMesh(VertexHelper mesh)
    {
        if (mesh.currentVertCount != 4) return;
        var lower = default(UIVertex);
        var upper = default(UIVertex);
        mesh.PopulateUIVertex(ref lower, 0);
        mesh.PopulateUIVertex(ref upper, 2);
        var left = lower.position.x;
        var right = upper.position.x;
        var bottom = lower.position.y;
        var top = upper.position.y;
        var u = upper.uv0.x;
        var v = lower.uv0.y;
        var tile = (upper.uv0.x - lower.uv0.x) * 0.25f;

        // Mirror the floral border at the right, away from the inventory slots.
        var side = (Plugin.Width - 640f) * 0.5f;
        for (var offset = 0f; offset < side; offset += 160f)
        {
            var length = Mathf.Min(160f, side - offset);
            var next = u - tile * (length / 160f);
            Quad(mesh, lower.color, right + offset, right + offset + length, bottom, top, u, next, v, upper.uv0.y);
            Quad(mesh, lower.color, left - offset - length, left - offset, bottom, top, next, u, v, upper.uv0.y);
            u = next;
            tile = -tile;
        }

        var extra = (Plugin.Height - 360f) * 0.5f;
        if (extra <= 0f) return;
        var edge = Mathf.Lerp(v, upper.uv0.y, extra / 134f);
        Quad(mesh, lower.color, left, right, bottom - extra, bottom, lower.uv0.x, upper.uv0.x, edge, v);
    }

    private static void Quad(VertexHelper mesh, Color32 color, float left, float right, float bottom, float top,
        float u0, float u1, float v0, float v1)
    {
        var i = mesh.currentVertCount;
        mesh.AddVert(new Vector3(left, bottom), color, new Vector2(u0, v0));
        mesh.AddVert(new Vector3(left, top), color, new Vector2(u0, v1));
        mesh.AddVert(new Vector3(right, top), color, new Vector2(u1, v1));
        mesh.AddVert(new Vector3(right, bottom), color, new Vector2(u1, v0));
        mesh.AddTriangle(i, i + 1, i + 2);
        mesh.AddTriangle(i + 2, i + 3, i);
    }
}
