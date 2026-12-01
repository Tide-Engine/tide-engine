// Commands: one declaration, called like a function; the payload is what a call passes, the rest is what the match
// hands the command's code.

using Tide;
using UnityEngine;
using static Tide.Match;
using static Lobby.TideCommands;
using Debug = Tide.Debug;

namespace Lobby
{
    public struct Name : IComponent
    {
        public string value;
        public PlayerID owner;
    }

    public struct Main : IScene { }

    public static class Names
    {
        [On, With(typeof(Main))]
        static void Setup(Spawned spawned) => Spawn(new Name { value = "nobody" }, new Owner());

        [Command]
        static void Rename(string name, ref Name mine, [Sender] PlayerID sender)
        {
            if (sender != mine.owner) return;
            if (name.Length == 0 || name.Length > 32) return;
            mine.value = name;
        }

        [Command]
        static void Shout([Sender] PlayerID sender, int loudness = 3) => Debug.Log($"shout {loudness}");

        [View, WithOwnership]
        static void Menu(in Name name, Entity entity)
        {
            if (name.value.Length == 0) TideCommands.Rename("Ada");
            if (name.value == "x") entity.Rename("Bo");
            TideCommands.Shout();
        }
    }
}
