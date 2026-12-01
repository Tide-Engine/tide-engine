// The collections rules: C#'s lists, maps and sets are shared references; Tide's are values. Each line that would
// mean something else in Tide is refused, with the copy as the fix.

using System.Collections.Generic;
using Tide;

public struct Bag : IComponent
{
    public List<int> items;
    public List<int> spare;
}

public struct Pair
{
    public List<int> items;
}

public struct Holder : ISingleton
{
    public Pair pair;
}

public static class Shares
{
    [System]
    static void Borrow(ref Bag bag)
    {
        var items = bag.items;
        items.Add(1);
    }

    [System]
    static void Repoint(ref Bag bag)
    {
        var items = bag.items; // expect: TCS0400
        items = bag.spare;
    }

    [System]
    static void Share(ref Bag bag)
    {
        bag.spare = bag.items; // expect: TCS0402
        bag.spare = new List<int>(bag.items);
    }

    [System]
    static void ThroughCopy(ref Holder holder)
    {
        var copy = holder.pair;
        copy.items.Add(2); // expect: TCS0401
    }
}
