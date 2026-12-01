// A MonoBehaviour of the game's, plain Assets: it reads the game's own struct through its entity and calls a command,
// with no assembly definition and nothing generated in between.
using UnityEngine;

namespace Balls
{
    using Tide;
    using Tide.Unity;

    public class BallLook : MonoBehaviour
    {
        void Update()
        {
            var entity = GetComponent<TideEntity>();
            if (entity == null || !entity.Showing) return;
            var at = entity.Get<Body>().position;
            transform.position = new Vector3(at.x / 40, at.y / 40, 0);
            if (UnityEngine.Input.GetKeyDown(KeyCode.Space)) Push();
        }

        public void Push()
        {
            GetComponent<TideEntity>().AsEntity().Push(Vector2.up);
        }
    }
}