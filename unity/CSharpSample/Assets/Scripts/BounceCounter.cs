using UnityEngine;

namespace Balls
{
    using Tide.Unity;

    // A script hearing the game's C# event and reading its singleton, as their own structs: On<Bounced> and
    // Get<Bounces>(), with no class of tide's in between; a handler that takes what was heard beside the event has its
    // tick, whether it's verified and its target (OnVerified's here).
    public sealed class BounceCounter : MonoBehaviour
    {
        public int heard, verified, counted;
        public float speed;
        public uint tick;          // The last verified one's
        public bool toldVerified;  // ...as it said
        public bool toTheWorld;    // ...sent to no entity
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

        void Confirmed(Bounced bounced, TideEventInfo info)
        {
            verified++;
            tick = info.Tick;
            toldVerified = info.Verified;
            toTheWorld = info.Target == null && info.TargetEntity.birth == 0;
        }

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