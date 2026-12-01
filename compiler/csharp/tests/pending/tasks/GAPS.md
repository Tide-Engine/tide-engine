# tasks: gaps

With the handlers written without `async` and `await` added back to the Tide by hand, the rest lowers to the example's C exactly (except `Color.white`, written as Unity's value). Commands lower as in the example: `Dash([Sender] PlayerID sender, Entity entity)` with `[With(typeof(Runner))]` is `command() Dash(PlayerID sender, with Runner)`, and `entity.Send(...)` is `this.Send(...)`.

1. **An async handler that changes a binding** (the spelling can't be written: C# refuses it)
   - C#: `[On] static async TideTask Countdown(RoundStarted started, ref Round round)` (Tasks.cs:51) and `[On] static async TideTask Sprint(Boost boost, ref Runner runner)` (Tasks.cs:74)
   - Got: `CS1988: Async methods cannot have ref, in or out parameters`. Taking them plainly (`Round round`) then gets `TCS0015: `round` is a parameter, and Tide's parameters don't change: copy it into a local first, or take it as `ref` to change the caller's`, whose advice C# refuses here.
   - Tide: `async event(RoundStarted) Countdown(mut Round round)` and `async event(Boost) Sprint(mut Runner runner)`
   - Needs a spelling: in an `async` handler, `in`/`ref` are impossible, so either a plain parameter that's written means `mut` there (Tide gets the binding again after each `await`, so a copy is what C# would see anyway), or an attribute (`[Mut] Round round`).
