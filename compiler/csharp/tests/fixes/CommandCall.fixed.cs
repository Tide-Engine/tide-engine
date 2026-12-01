using Tide;

public struct Name : IComponent
{
    public string value;
}

public static class Names
{
    [Command]
    static void Rename(string name, ref Name mine, [Sender] PlayerID sender) => mine.value = name;

    [View]
    static void Menu(in Name name)
    {
        if (name.value.Length == 0) TideCommands.Rename("Ada");
    }
}
