#pragma once

#include <stdbool.h>

// `tidec --csharp-api <out.cs>`: every built-in of Tide's as C# declarations, which game code written in C# compiles
// against (notes/csharp-front-end.md, The generated API). It's written from the compiler's own tables: the built-in
// functions and constants (builtins.c), the settings, the built-in types (types.c), and the declarations the checker
// makes for every program (check.c: Time, Owner, Transform, Session, the events, the enums, the devices) and the
// Tide code it compiles in (web.tide, storage.tide, draw.tide's gradients). The calls the checker takes by name, which
// no table lists (Session.Open, Scene.Load, Wait.Seconds, a grid's and a texture's methods...), are written here.
// The bodies are never run: the lowering reads the signatures. False after saying why on stderr.
bool csharp_api_write(const char *path);

struct program;
struct sb;

// `tidec --csharp-data`: what a checked program's files declare, as C# for game C# outside Unity (tide-cs --tide): a
// data struct of each type and each enum as tide unity writes them (csharp_data.h), and each namespace's functions as
// the statics of a class of its last name (`Tide.Game.Box3D.Box3D`). Into `out`.
void csharp_data_print(const struct program *prog, struct sb *out);
