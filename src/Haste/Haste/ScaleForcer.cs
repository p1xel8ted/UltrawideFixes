namespace Haste;

internal class ScaleForcer : MonoBehaviour
{
    private readonly ScaleOverride _main = new();
    private readonly ScaleOverride _box = new();
    private readonly ScaleOverride _tier = new();

    private void OnEnable() => UpdateScale();
    private void LateUpdate() => UpdateScale();
    private void OnDisable() => Restore();
    private void OnDestroy() => Restore();

    private void Restore()
    {
        _main.Restore();
        _box.Restore();
        _tier.Restore();
    }

    private void UpdateScale()
    {
        var aspect = Plugin.CurrentAspect;
        if (!(aspect >= 3.5f))
        {
            Restore();
            return;
        }

        // The animator can replace either child while the panel stays enabled.
        var root = transform;
        var box = root.Find("Anim/Box");
        var tier = root.Find("Anim/TeirDisplay");
        _box.ReleaseIfChanged(box);
        _tier.ReleaseIfChanged(tier);

        var widest = aspect >= 5.3f;
        _main.Apply(root, widest ? 2.1f : 1.5f);
        _box.Apply(box, widest ? 0.5f : 0.7f);
        _tier.Apply(tier, widest ? 0.5f : 0.7f);
    }

    private sealed class ScaleOverride
    {
        private Transform _target;
        private float _baseline;
        private float _applied;

        public void ReleaseIfChanged(Transform current)
        {
            if (!_target || _target != current)
            {
                Restore();
            }
        }

        public void Apply(Transform target, float x)
        {
            if (!target) return;

            var scale = target.localScale;
            // An animator write becomes the new baseline, even between wide modes.
            if (!_target || scale.x != _applied)
            {
                _baseline = scale.x;
            }

            _target = target;
            _applied = x;
            if (scale.x == x) return;
            scale.x = x;
            target.localScale = scale;
        }

        public void Restore()
        {
            var target = _target;
            _target = null;
            if (!target) return;

            var scale = target.localScale;
            if (scale.x != _applied || scale.x == _baseline) return;
            scale.x = _baseline;
            target.localScale = scale;
        }
    }
}
