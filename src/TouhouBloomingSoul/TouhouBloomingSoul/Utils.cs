namespace TouhouBloomingSoul;

internal static class Utils
{
    extension(GameObject obj)
    {
        internal string GetPath()
        {
            if (obj == null) return string.Empty;
            var path = obj.name;
            var current = obj.transform.parent;
            while (current != null)
            {
                path = current.name + "/" + path;
                current = current.parent;
            }

            return path;
        }

        internal T TryAddComponent<T>() where T : Component
        {
            if (obj == null) return null;
            var existing = obj.GetComponent<T>();
            return existing != null ? existing : obj.AddComponent<T>();
        }
    }
}
