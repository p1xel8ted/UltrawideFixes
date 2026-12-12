namespace DarkestDungeon2;

// The game moves the stagecoach, its horses and the driving camera only in physics steps, 75 times a second,
// so at higher frame rates some frames show no movement. This draws the horses and camera targets part way
// between the last two steps every frame, the same way Unity does for the coach and wagon themselves.
internal sealed class StagecoachSmoother : MonoBehaviour
{
    private sealed class Track
    {
        public Vector3 BeforePosition, AfterPosition;
        public Quaternion BeforeRotation, AfterRotation;
    }

    internal StageCoachVehicleControlBhv Coach;

    private readonly Dictionary<Transform, Track> _horses = new();
    private readonly Track _follow = new();
    private readonly Track _lookAt = new();
    private bool _driving;
    private bool _targets;

    // Puts back where things really are before the game's step, so it works from those and not from the drawn ones.
    internal void BeforeStep()
    {
        if (!_driving) return;

        foreach (var pair in _horses.Where(p => p.Key))
        {
            pair.Key.localPosition = pair.Value.AfterPosition;
            pair.Key.localRotation = pair.Value.AfterRotation;
        }

        if (_targets)
        {
            Coach.m_CameraFollowTarget.position = _follow.AfterPosition;
            Coach.m_CameraLookAtTarget.position = _lookAt.AfterPosition;
        }
    }

    internal void AfterStep()
    {
        var map = SingletonMonoBehaviour<MapMgrBhv>.Instance;
        var wasDriving = _driving;
        _driving = map && map.IsInDrivingState() && Coach.IsPlayable();
        if (!_driving)
        {
            _horses.Clear();
            _targets = false;
            return;
        }

        foreach (var horse in Coach.m_HorseBhvs.Where(h => h))
        {
            var t = horse.transform;
            if (!wasDriving || !_horses.TryGetValue(t, out var track))
            {
                track = new Track { AfterPosition = t.localPosition, AfterRotation = t.localRotation };
                _horses[t] = track;
            }

            Step(track, t.localPosition, t.localRotation);
        }

        var wasTargets = _targets;
        _targets = Coach.m_cameraTargetsUpdatedLastFrame;
        if (!_targets) return;

        if (!wasTargets || !wasDriving)
        {
            _follow.AfterPosition = Coach.m_CameraFollowTarget.position;
            _lookAt.AfterPosition = Coach.m_CameraLookAtTarget.position;
        }

        Step(_follow, Coach.m_CameraFollowTarget.position, Quaternion.identity);
        Step(_lookAt, Coach.m_CameraLookAtTarget.position, Quaternion.identity);
    }

    private static void Step(Track track, Vector3 position, Quaternion rotation)
    {
        track.BeforePosition = track.AfterPosition;
        track.BeforeRotation = track.AfterRotation;
        track.AfterPosition = position;
        track.AfterRotation = rotation;
    }

    private void Update()
    {
        if (!_driving || !Coach) return;

        var blend = Time.fixedDeltaTime > 0f ? Mathf.Clamp01((Time.time - Time.fixedTime) / Time.fixedDeltaTime) : 1f;
        foreach (var pair in _horses.Where(p => p.Key))
        {
            pair.Key.localPosition = Vector3.Lerp(pair.Value.BeforePosition, pair.Value.AfterPosition, blend);
            pair.Key.localRotation = Quaternion.Slerp(pair.Value.BeforeRotation, pair.Value.AfterRotation, blend);
        }

        if (!_targets) return;

        Coach.m_CameraFollowTarget.position = Vector3.Lerp(_follow.BeforePosition, _follow.AfterPosition, blend);
        Coach.m_CameraLookAtTarget.position = Vector3.Lerp(_lookAt.BeforePosition, _lookAt.AfterPosition, blend);
    }
}
