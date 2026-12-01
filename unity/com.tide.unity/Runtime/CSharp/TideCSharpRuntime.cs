// Between the game's C# (Tide.Api, which game code compiles against) and the runtime, which doesn't reference it (its
// own code is in namespace Tide, where the API's Time, Debug and the rest would be the names it means by Unity's).
// notes/csharp-front-end.md, In Unity.

namespace Tide.Unity
{
    public static class TideCSharpRuntime
    {
        // A command called from plain C# (the generated TideCommands.X(...), through Tide.Commands.Submit) goes to the
        // running match, as a script's TideRunner.SendCommand: to the entity given, or the match with none
        [global::UnityEngine.RuntimeInitializeOnLoadMethod(global::UnityEngine.RuntimeInitializeLoadType.SubsystemRegistration)]
        static void Hook()
        {
            Commands.Sink = Submit;
            // A Tide.Texture of a struct of the game's own C# holds one of Unity's textures, by Tide.Api's number
            TideLayout.TextureNumber = UnityTextures.Of;
            TideLayout.TextureOf = UnityTextures.At;
        }

        static void Submit(string command, Entity? entity, object[] values)
        {
            var runner = TideRunner.Current;
            if (runner == null || !runner.Running)
            {
                global::UnityEngine.Debug.LogWarning($"Tide: `{command}` was called with no match running, so it goes nowhere");
                return;
            }
            var target = entity.HasValue ? new TideEntityId { birth = entity.Value.birth, lineage = entity.Value.lineage } : default;
            runner.SendCommand(command, target, values);
        }

        // The entity a TideEntity's GameObject shows this frame, as game C# has it (`player.AsEntity().Grow(4)`): none
        // where it shows none
        public static Entity AsEntity(this TideEntity view)
        {
            return view != null && view.Showing ? new Entity(view.Entity.Birth, view.Entity.Lineage) : default;
        }

        public static Entity AsEntity(this TideEntityId id) => new Entity(id.birth, id.lineage);
    }
}
