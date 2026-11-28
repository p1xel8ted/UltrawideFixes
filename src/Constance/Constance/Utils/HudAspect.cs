namespace Constance.Utils;

public class HudAspect : MonoBehaviour
{
    private float originalPosX;
    private RectTransform rectTransform;
    private float originalAnchoredX;
    public bool rightSideHud;

    private void Awake()
    {
        originalPosX = transform.localPosition.x;

        // The canvas can still be 16:9 wide here, so keep the distance from the anchor instead.
        rectTransform = transform as RectTransform;
        if (rectTransform) originalAnchoredX = rectTransform.anchoredPosition.x;
        Plugin.Log.LogInfo($"HudAspect Awake on {name}: originalPosX = {originalPosX}, originalAnchoredX = {originalAnchoredX}");
    }

    private void LateUpdate()
    {
        var hudValue = Plugin.GetHudValue();

        if (rightSideHud)
        {
            // Right-aligned HUD element
            if (!rectTransform) return;
            var targetX = originalAnchoredX - hudValue;
            if (Mathf.Approximately(rectTransform.anchoredPosition.x, targetX)) return;
            rectTransform.anchoredPosition = rectTransform.anchoredPosition with { x = targetX };
            Plugin.Log.LogInfo($"Adjusted HUD anchored x on {name} to {targetX} for current aspect");
            return;
        }

        if (Mathf.Approximately(transform.localPosition.x, hudValue)) return;
        transform.localPosition = transform.localPosition with { x = hudValue };
        Plugin.Log.LogInfo($"Adjusted HUD position.x {name} to {hudValue} for current aspect");
    }
}
