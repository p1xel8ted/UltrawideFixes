namespace AILimit;

// Keeps the menu strips, backdrops and HUD parts where the fix wants them, after the game has had its turn each frame.
public class UiKeeper : MonoBehaviour
{
    private void LateUpdate()
    {
        Patches.SizeStrips();
        Patches.PlaceHud();
        Patches.SizeBackdrops();
    }
}
