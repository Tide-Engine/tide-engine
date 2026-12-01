// The newer spelling of filters, for projects on C# 11 or newer: `[With<Ball>]` is `[With(typeof(Ball))]`. Declared
// here, in the package's own assembly (compiled as C# 11, see csc.rsp beside it); a project on C# 9 never names them.

using System;

namespace Tide
{
    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Struct, AllowMultiple = true)]
    public sealed class WithAttribute<T> : Attribute where T : struct
    {
        public bool Local;
    }

    [AttributeUsage(AttributeTargets.Method | AttributeTargets.Struct, AllowMultiple = true)]
    public sealed class WithoutAttribute<T> : Attribute where T : struct
    {
        public bool Local;
    }
}
