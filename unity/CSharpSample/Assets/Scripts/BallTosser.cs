using Balls;
using Tide;
using UnityEngine;

// Plain C# calling the game's command: TideCommands.Toss is written by Tide's source generator from Game.Toss, and a
// call of it from a MonoBehaviour is submitted to the running match, here to this machine's player's entity.
public sealed class BallTosser : MonoBehaviour
{
    public void TossFrom(Tide.TideEntity player, Vector2 velocity)
    {
        player.AsEntity().Toss(velocity);
    }
}
