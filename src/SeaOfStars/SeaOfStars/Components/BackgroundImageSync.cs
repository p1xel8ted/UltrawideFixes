namespace SeaOfStars.Components;

/// <summary>
/// Keeps the widened background copy looking like the screen's own image. The game keeps
/// changing that image (fade colours, for example), so the copy has to follow it.
/// </summary>
public class BackgroundImageSync : MonoBehaviour
{
    internal Image Source;
    internal Image Target;

    private void LateUpdate()
    {
        if (!Source || !Target) return;

        Target.color = Source.color;
        Target.sprite = Source.sprite;
    }
}
