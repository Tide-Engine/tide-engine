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
            // Called on an entity that's none (`view.AsEntity().Toss()` where the view shows none, or shows one of this
            // machine's local entities, which no command goes to): refused rather than sent to the match with no entity.
            // TideCommands.Toss(...) with no entity is the match's.
            if (entity.HasValue && entity.Value == default)
            {
                if (TideRunner.FirstRefusal(typeof(Entity), "no entity " + command))
                {
                    global::UnityEngine.Debug.LogError($"Tide: `{command}` was called on no entity, so it wasn't sent: the Entity is none, as AsEntity() gives for a GameObject that shows none or that shows a local entity (this machine's, which no command goes to). Call TideCommands.{command}(...) with no entity for the match, or on a match entity");
                }
                return;
            }
            var target = entity.HasValue ? new TideEntityId { birth = entity.Value.birth, lineage = entity.Value.lineage } : default;
            runner.SendCommand(command, target, values);
        }

        // The entity a TideEntity's GameObject shows this frame, as game C# has it (`player.AsEntity().Grow(4)`): none
        // where it shows none, or a local entity, which is no Entity (AsLocalEntity), and which a command refuses
        public static Entity AsEntity(this TideEntity view)
        {
            return view != null && view.Showing && !view.Local ? new Entity(view.Entity.Birth, view.Entity.Lineage) : default;
        }

        public static Entity AsEntity(this TideEntityId id) => new Entity(id.birth, id.lineage);

        // ...and the local entity it shows, by its local world's handle: none where it shows a match entity or none
        public static LocalEntity AsLocalEntity(this TideEntity view)
        {
            return view != null && view.Showing && view.Local ? new LocalEntity(view.Entity.Birth, view.Entity.Lineage) : default;
        }

        public static LocalEntity AsLocalEntity(this TideLocalEntityId id) => new LocalEntity(id.birth, id.lineage);

        // The GameObject a local entity shows through this frame (a view rule's, or a local scene's): what a LocalEntity
        // field of a data struct holds (`runner.GameObjectOf(runner.Get<Lights>().last)`). Null for none, or one nothing
        // shows.
        public static global::UnityEngine.GameObject GameObjectOf(this TideRunner runner, LocalEntity entity)
        {
            return runner != null ? runner.GameObjectOf(new TideLocalEntityId { birth = entity.birth, lineage = entity.lineage }) : null;
        }
    }
}
