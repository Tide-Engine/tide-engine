using UnityEngine;

namespace Balls
{
    using Tide;
    using Tide.Unity;

    // Plain C# calling the game's command: TideCommands.Toss is written by Tide's source generator from Game.Toss, and a
    // call of it from a MonoBehaviour is submitted to the running match, here to this machine's player's entity.
    public sealed class BallTosser : MonoBehaviour
    {
        public void TossFrom(TideEntity player)
        {
            player.AsEntity().Toss(new Vector2(0, 100));
        }
    }
}