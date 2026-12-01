using UnityEngine;

namespace Balls
{
    using Tide.Unity;

    // A script hearing the game's C# event and reading its singleton, as their own structs: On<Bounced> and
    // Get<Bounces>(), with no class of tide's in between.
    public sealed class BounceCounter : MonoBehaviour
    {
        public int heard, verified, counted;
        public float speed;
        TideRunner runner;

        void Start()
        {
            runner = TideRunner.Current;
            runner.On<Bounced>(Heard);
            runner.OnVerified<Bounced>(Confirmed);
        }

        void Heard(Bounced bounced)
        {
            heard++;
            speed = bounced.speed;
        }

        void Confirmed(Bounced bounced) => verified++;

        void Update()
        {
            if (runner != null) counted = runner.Get<Bounces>().count;
        }

        void OnDestroy()
        {
            if (runner == null) return;
            runner.Off<Bounced>(Heard);
            runner.OffVerified<Bounced>(Confirmed);
        }
    }
}