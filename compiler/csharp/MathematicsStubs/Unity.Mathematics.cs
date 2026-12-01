// A stand-in for Unity.Mathematics, generated once, so the C# front end's prototype compiles game C# and Tide's API
// without Unity. Its types, conversions and math's common functions have Unity.Mathematics' signatures; their
// bodies aren't Unity's and nothing runs them: the lowering reads signatures. In Unity, Unity's own is referenced.

namespace Unity.Mathematics
{
    public enum RotationOrder : byte { XYZ, XZY, YXZ, YZX, ZXY, ZYX, Default = ZXY }

    public struct bool2 : System.IEquatable<bool2>
    {
        public bool x; public bool y;
        public static readonly bool2 zero;
        public bool2(bool x, bool y) { this.x = x; this.y = y; }
        public bool2(bool v) { x = v; y = v; }
        public static implicit operator bool2(bool v) => new bool2(v, v);
        public static bool2 operator &(bool2 a, bool2 b) => new bool2(a.x & b.x, a.y & b.y);
        public static bool2 operator |(bool2 a, bool2 b) => new bool2(a.x | b.x, a.y | b.y);
        public static bool2 operator ^(bool2 a, bool2 b) => new bool2(a.x ^ b.x, a.y ^ b.y);
        public static bool2 operator !(bool2 a) => new bool2(!a.x, !a.y);
        public static bool2 operator ==(bool2 a, bool2 b) => new bool2(a.x == b.x, a.y == b.y);
        public static bool2 operator ==(bool2 a, bool b) => new bool2(a.x == b, a.y == b);
        public static bool2 operator ==(bool a, bool2 b) => new bool2(a == b.x, a == b.y);
        public static bool2 operator !=(bool2 a, bool2 b) => new bool2(a.x != b.x, a.y != b.y);
        public static bool2 operator !=(bool2 a, bool b) => new bool2(a.x != b, a.y != b);
        public static bool2 operator !=(bool a, bool2 b) => new bool2(a != b.x, a != b.y);
        public bool2 yx { get => new bool2(y, x); set { y = value.x; x = value.y; } }
        public bool this[int index] { get => index == 0 ? x : index == 1 ? y : y; set { if (index == 0) x = value; if (index == 1) y = value; } }
        public bool Equals(bool2 other) => x == other.x && y == other.y;
        public override bool Equals(object other) => other is bool2 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode();
        public override string ToString() => $"bool2({x}, {y})";
    }

    public struct bool3 : System.IEquatable<bool3>
    {
        public bool x; public bool y; public bool z;
        public static readonly bool3 zero;
        public bool3(bool x, bool y, bool z) { this.x = x; this.y = y; this.z = z; }
        public bool3(bool v) { x = v; y = v; z = v; }
        public bool3(bool2 xy, bool z) { x = xy.x; y = xy.y; this.z = z; }
        public bool3(bool x, bool2 yz) { this.x = x; y = yz.x; z = yz.y; }
        public static implicit operator bool3(bool v) => new bool3(v, v, v);
        public static bool3 operator &(bool3 a, bool3 b) => new bool3(a.x & b.x, a.y & b.y, a.z & b.z);
        public static bool3 operator |(bool3 a, bool3 b) => new bool3(a.x | b.x, a.y | b.y, a.z | b.z);
        public static bool3 operator ^(bool3 a, bool3 b) => new bool3(a.x ^ b.x, a.y ^ b.y, a.z ^ b.z);
        public static bool3 operator !(bool3 a) => new bool3(!a.x, !a.y, !a.z);
        public static bool3 operator ==(bool3 a, bool3 b) => new bool3(a.x == b.x, a.y == b.y, a.z == b.z);
        public static bool3 operator ==(bool3 a, bool b) => new bool3(a.x == b, a.y == b, a.z == b);
        public static bool3 operator ==(bool a, bool3 b) => new bool3(a == b.x, a == b.y, a == b.z);
        public static bool3 operator !=(bool3 a, bool3 b) => new bool3(a.x != b.x, a.y != b.y, a.z != b.z);
        public static bool3 operator !=(bool3 a, bool b) => new bool3(a.x != b, a.y != b, a.z != b);
        public static bool3 operator !=(bool a, bool3 b) => new bool3(a != b.x, a != b.y, a != b.z);
        public bool2 xy { get => new bool2(x, y); set { x = value.x; y = value.y; } }
        public bool2 yx { get => new bool2(y, x); set { y = value.x; x = value.y; } }
        public bool2 xz { get => new bool2(x, z); set { x = value.x; z = value.y; } }
        public bool2 yz { get => new bool2(y, z); set { y = value.x; z = value.y; } }
        public bool2 zx { get => new bool2(z, x); set { z = value.x; x = value.y; } }
        public bool2 zy { get => new bool2(z, y); set { z = value.x; y = value.y; } }
        public bool this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : z; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; } }
        public bool Equals(bool3 other) => x == other.x && y == other.y && z == other.z;
        public override bool Equals(object other) => other is bool3 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode();
        public override string ToString() => $"bool3({x}, {y}, {z})";
    }

    public struct bool4 : System.IEquatable<bool4>
    {
        public bool x; public bool y; public bool z; public bool w;
        public static readonly bool4 zero;
        public bool4(bool x, bool y, bool z, bool w) { this.x = x; this.y = y; this.z = z; this.w = w; }
        public bool4(bool v) { x = v; y = v; z = v; w = v; }
        public bool4(bool3 xyz, bool w) { x = xyz.x; y = xyz.y; z = xyz.z; this.w = w; }
        public bool4(bool2 xy, bool2 zw) { x = xy.x; y = xy.y; z = zw.x; w = zw.y; }
        public bool4(bool2 xy, bool z, bool w) { x = xy.x; y = xy.y; this.z = z; this.w = w; }
        public static implicit operator bool4(bool v) => new bool4(v, v, v, v);
        public static bool4 operator &(bool4 a, bool4 b) => new bool4(a.x & b.x, a.y & b.y, a.z & b.z, a.w & b.w);
        public static bool4 operator |(bool4 a, bool4 b) => new bool4(a.x | b.x, a.y | b.y, a.z | b.z, a.w | b.w);
        public static bool4 operator ^(bool4 a, bool4 b) => new bool4(a.x ^ b.x, a.y ^ b.y, a.z ^ b.z, a.w ^ b.w);
        public static bool4 operator !(bool4 a) => new bool4(!a.x, !a.y, !a.z, !a.w);
        public static bool4 operator ==(bool4 a, bool4 b) => new bool4(a.x == b.x, a.y == b.y, a.z == b.z, a.w == b.w);
        public static bool4 operator ==(bool4 a, bool b) => new bool4(a.x == b, a.y == b, a.z == b, a.w == b);
        public static bool4 operator ==(bool a, bool4 b) => new bool4(a == b.x, a == b.y, a == b.z, a == b.w);
        public static bool4 operator !=(bool4 a, bool4 b) => new bool4(a.x != b.x, a.y != b.y, a.z != b.z, a.w != b.w);
        public static bool4 operator !=(bool4 a, bool b) => new bool4(a.x != b, a.y != b, a.z != b, a.w != b);
        public static bool4 operator !=(bool a, bool4 b) => new bool4(a != b.x, a != b.y, a != b.z, a != b.w);
        public bool2 xy { get => new bool2(x, y); set { x = value.x; y = value.y; } }
        public bool2 yx { get => new bool2(y, x); set { y = value.x; x = value.y; } }
        public bool2 xz { get => new bool2(x, z); set { x = value.x; z = value.y; } }
        public bool2 yz { get => new bool2(y, z); set { y = value.x; z = value.y; } }
        public bool2 zx { get => new bool2(z, x); set { z = value.x; x = value.y; } }
        public bool2 zy { get => new bool2(z, y); set { z = value.x; y = value.y; } }
        public bool3 xyz { get => new bool3(x, y, z); set { x = value.x; y = value.y; z = value.z; } }
        public bool2 zw { get => new bool2(z, w); set { z = value.x; w = value.y; } }
        public bool2 xw { get => new bool2(x, w); set { x = value.x; w = value.y; } }
        public bool2 yw { get => new bool2(y, w); set { y = value.x; w = value.y; } }
        public bool this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : index == 3 ? w : w; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; if (index == 3) w = value; } }
        public bool Equals(bool4 other) => x == other.x && y == other.y && z == other.z && w == other.w;
        public override bool Equals(object other) => other is bool4 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode() ^ w.GetHashCode();
        public override string ToString() => $"bool4({x}, {y}, {z}, {w})";
    }

    public struct int2 : System.IEquatable<int2>
    {
        public int x; public int y;
        public static readonly int2 zero;
        public int2(int x, int y) { this.x = x; this.y = y; }
        public int2(int v) { x = v; y = v; }
        public static implicit operator int2(int v) => new int2(v, v);
        public static explicit operator int2(float v) => new int2((int)v, (int)v);
        public static explicit operator int2(float2 v) => new int2((int)v.x, (int)v.y);
        public static explicit operator int2(double v) => new int2((int)v, (int)v);
        public static explicit operator int2(double2 v) => new int2((int)v.x, (int)v.y);
        public static int2 operator +(int2 a, int2 b) => new int2(a.x + b.x, a.y + b.y);
        public static int2 operator +(int2 a, int b) => new int2(a.x + b, a.y + b);
        public static int2 operator +(int a, int2 b) => new int2(a + b.x, a + b.y);
        public static int2 operator -(int2 a, int2 b) => new int2(a.x - b.x, a.y - b.y);
        public static int2 operator -(int2 a, int b) => new int2(a.x - b, a.y - b);
        public static int2 operator -(int a, int2 b) => new int2(a - b.x, a - b.y);
        public static int2 operator *(int2 a, int2 b) => new int2(a.x * b.x, a.y * b.y);
        public static int2 operator *(int2 a, int b) => new int2(a.x * b, a.y * b);
        public static int2 operator *(int a, int2 b) => new int2(a * b.x, a * b.y);
        public static int2 operator /(int2 a, int2 b) => new int2(a.x / b.x, a.y / b.y);
        public static int2 operator /(int2 a, int b) => new int2(a.x / b, a.y / b);
        public static int2 operator /(int a, int2 b) => new int2(a / b.x, a / b.y);
        public static int2 operator %(int2 a, int2 b) => new int2(a.x % b.x, a.y % b.y);
        public static int2 operator %(int2 a, int b) => new int2(a.x % b, a.y % b);
        public static int2 operator %(int a, int2 b) => new int2(a % b.x, a % b.y);
        public static int2 operator -(int2 a) => new int2(-a.x, -a.y);
        public static int2 operator +(int2 a) => a;
        public static bool2 operator <(int2 a, int2 b) => new bool2(a.x < b.x, a.y < b.y);
        public static bool2 operator <(int2 a, int b) => new bool2(a.x < b, a.y < b);
        public static bool2 operator <(int a, int2 b) => new bool2(a < b.x, a < b.y);
        public static bool2 operator <=(int2 a, int2 b) => new bool2(a.x <= b.x, a.y <= b.y);
        public static bool2 operator <=(int2 a, int b) => new bool2(a.x <= b, a.y <= b);
        public static bool2 operator <=(int a, int2 b) => new bool2(a <= b.x, a <= b.y);
        public static bool2 operator >(int2 a, int2 b) => new bool2(a.x > b.x, a.y > b.y);
        public static bool2 operator >(int2 a, int b) => new bool2(a.x > b, a.y > b);
        public static bool2 operator >(int a, int2 b) => new bool2(a > b.x, a > b.y);
        public static bool2 operator >=(int2 a, int2 b) => new bool2(a.x >= b.x, a.y >= b.y);
        public static bool2 operator >=(int2 a, int b) => new bool2(a.x >= b, a.y >= b);
        public static bool2 operator >=(int a, int2 b) => new bool2(a >= b.x, a >= b.y);
        public static int2 operator &(int2 a, int2 b) => new int2(a.x & b.x, a.y & b.y);
        public static int2 operator |(int2 a, int2 b) => new int2(a.x | b.x, a.y | b.y);
        public static int2 operator ^(int2 a, int2 b) => new int2(a.x ^ b.x, a.y ^ b.y);
        public static int2 operator ~(int2 a) => new int2(~a.x, ~a.y);
        public static bool2 operator ==(int2 a, int2 b) => new bool2(a.x == b.x, a.y == b.y);
        public static bool2 operator ==(int2 a, int b) => new bool2(a.x == b, a.y == b);
        public static bool2 operator ==(int a, int2 b) => new bool2(a == b.x, a == b.y);
        public static bool2 operator !=(int2 a, int2 b) => new bool2(a.x != b.x, a.y != b.y);
        public static bool2 operator !=(int2 a, int b) => new bool2(a.x != b, a.y != b);
        public static bool2 operator !=(int a, int2 b) => new bool2(a != b.x, a != b.y);
        public int2 yx { get => new int2(y, x); set { y = value.x; x = value.y; } }
        public int this[int index] { get => index == 0 ? x : index == 1 ? y : y; set { if (index == 0) x = value; if (index == 1) y = value; } }
        public bool Equals(int2 other) => x == other.x && y == other.y;
        public override bool Equals(object other) => other is int2 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode();
        public override string ToString() => $"int2({x}, {y})";
    }

    public struct int3 : System.IEquatable<int3>
    {
        public int x; public int y; public int z;
        public static readonly int3 zero;
        public int3(int x, int y, int z) { this.x = x; this.y = y; this.z = z; }
        public int3(int v) { x = v; y = v; z = v; }
        public int3(int2 xy, int z) { x = xy.x; y = xy.y; this.z = z; }
        public int3(int x, int2 yz) { this.x = x; y = yz.x; z = yz.y; }
        public static implicit operator int3(int v) => new int3(v, v, v);
        public static explicit operator int3(float v) => new int3((int)v, (int)v, (int)v);
        public static explicit operator int3(float3 v) => new int3((int)v.x, (int)v.y, (int)v.z);
        public static explicit operator int3(double v) => new int3((int)v, (int)v, (int)v);
        public static explicit operator int3(double3 v) => new int3((int)v.x, (int)v.y, (int)v.z);
        public static int3 operator +(int3 a, int3 b) => new int3(a.x + b.x, a.y + b.y, a.z + b.z);
        public static int3 operator +(int3 a, int b) => new int3(a.x + b, a.y + b, a.z + b);
        public static int3 operator +(int a, int3 b) => new int3(a + b.x, a + b.y, a + b.z);
        public static int3 operator -(int3 a, int3 b) => new int3(a.x - b.x, a.y - b.y, a.z - b.z);
        public static int3 operator -(int3 a, int b) => new int3(a.x - b, a.y - b, a.z - b);
        public static int3 operator -(int a, int3 b) => new int3(a - b.x, a - b.y, a - b.z);
        public static int3 operator *(int3 a, int3 b) => new int3(a.x * b.x, a.y * b.y, a.z * b.z);
        public static int3 operator *(int3 a, int b) => new int3(a.x * b, a.y * b, a.z * b);
        public static int3 operator *(int a, int3 b) => new int3(a * b.x, a * b.y, a * b.z);
        public static int3 operator /(int3 a, int3 b) => new int3(a.x / b.x, a.y / b.y, a.z / b.z);
        public static int3 operator /(int3 a, int b) => new int3(a.x / b, a.y / b, a.z / b);
        public static int3 operator /(int a, int3 b) => new int3(a / b.x, a / b.y, a / b.z);
        public static int3 operator %(int3 a, int3 b) => new int3(a.x % b.x, a.y % b.y, a.z % b.z);
        public static int3 operator %(int3 a, int b) => new int3(a.x % b, a.y % b, a.z % b);
        public static int3 operator %(int a, int3 b) => new int3(a % b.x, a % b.y, a % b.z);
        public static int3 operator -(int3 a) => new int3(-a.x, -a.y, -a.z);
        public static int3 operator +(int3 a) => a;
        public static bool3 operator <(int3 a, int3 b) => new bool3(a.x < b.x, a.y < b.y, a.z < b.z);
        public static bool3 operator <(int3 a, int b) => new bool3(a.x < b, a.y < b, a.z < b);
        public static bool3 operator <(int a, int3 b) => new bool3(a < b.x, a < b.y, a < b.z);
        public static bool3 operator <=(int3 a, int3 b) => new bool3(a.x <= b.x, a.y <= b.y, a.z <= b.z);
        public static bool3 operator <=(int3 a, int b) => new bool3(a.x <= b, a.y <= b, a.z <= b);
        public static bool3 operator <=(int a, int3 b) => new bool3(a <= b.x, a <= b.y, a <= b.z);
        public static bool3 operator >(int3 a, int3 b) => new bool3(a.x > b.x, a.y > b.y, a.z > b.z);
        public static bool3 operator >(int3 a, int b) => new bool3(a.x > b, a.y > b, a.z > b);
        public static bool3 operator >(int a, int3 b) => new bool3(a > b.x, a > b.y, a > b.z);
        public static bool3 operator >=(int3 a, int3 b) => new bool3(a.x >= b.x, a.y >= b.y, a.z >= b.z);
        public static bool3 operator >=(int3 a, int b) => new bool3(a.x >= b, a.y >= b, a.z >= b);
        public static bool3 operator >=(int a, int3 b) => new bool3(a >= b.x, a >= b.y, a >= b.z);
        public static int3 operator &(int3 a, int3 b) => new int3(a.x & b.x, a.y & b.y, a.z & b.z);
        public static int3 operator |(int3 a, int3 b) => new int3(a.x | b.x, a.y | b.y, a.z | b.z);
        public static int3 operator ^(int3 a, int3 b) => new int3(a.x ^ b.x, a.y ^ b.y, a.z ^ b.z);
        public static int3 operator ~(int3 a) => new int3(~a.x, ~a.y, ~a.z);
        public static bool3 operator ==(int3 a, int3 b) => new bool3(a.x == b.x, a.y == b.y, a.z == b.z);
        public static bool3 operator ==(int3 a, int b) => new bool3(a.x == b, a.y == b, a.z == b);
        public static bool3 operator ==(int a, int3 b) => new bool3(a == b.x, a == b.y, a == b.z);
        public static bool3 operator !=(int3 a, int3 b) => new bool3(a.x != b.x, a.y != b.y, a.z != b.z);
        public static bool3 operator !=(int3 a, int b) => new bool3(a.x != b, a.y != b, a.z != b);
        public static bool3 operator !=(int a, int3 b) => new bool3(a != b.x, a != b.y, a != b.z);
        public int2 xy { get => new int2(x, y); set { x = value.x; y = value.y; } }
        public int2 yx { get => new int2(y, x); set { y = value.x; x = value.y; } }
        public int2 xz { get => new int2(x, z); set { x = value.x; z = value.y; } }
        public int2 yz { get => new int2(y, z); set { y = value.x; z = value.y; } }
        public int2 zx { get => new int2(z, x); set { z = value.x; x = value.y; } }
        public int2 zy { get => new int2(z, y); set { z = value.x; y = value.y; } }
        public int this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : z; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; } }
        public bool Equals(int3 other) => x == other.x && y == other.y && z == other.z;
        public override bool Equals(object other) => other is int3 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode();
        public override string ToString() => $"int3({x}, {y}, {z})";
    }

    public struct int4 : System.IEquatable<int4>
    {
        public int x; public int y; public int z; public int w;
        public static readonly int4 zero;
        public int4(int x, int y, int z, int w) { this.x = x; this.y = y; this.z = z; this.w = w; }
        public int4(int v) { x = v; y = v; z = v; w = v; }
        public int4(int3 xyz, int w) { x = xyz.x; y = xyz.y; z = xyz.z; this.w = w; }
        public int4(int2 xy, int2 zw) { x = xy.x; y = xy.y; z = zw.x; w = zw.y; }
        public int4(int2 xy, int z, int w) { x = xy.x; y = xy.y; this.z = z; this.w = w; }
        public static implicit operator int4(int v) => new int4(v, v, v, v);
        public static explicit operator int4(float v) => new int4((int)v, (int)v, (int)v, (int)v);
        public static explicit operator int4(float4 v) => new int4((int)v.x, (int)v.y, (int)v.z, (int)v.w);
        public static explicit operator int4(double v) => new int4((int)v, (int)v, (int)v, (int)v);
        public static explicit operator int4(double4 v) => new int4((int)v.x, (int)v.y, (int)v.z, (int)v.w);
        public static int4 operator +(int4 a, int4 b) => new int4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w);
        public static int4 operator +(int4 a, int b) => new int4(a.x + b, a.y + b, a.z + b, a.w + b);
        public static int4 operator +(int a, int4 b) => new int4(a + b.x, a + b.y, a + b.z, a + b.w);
        public static int4 operator -(int4 a, int4 b) => new int4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w);
        public static int4 operator -(int4 a, int b) => new int4(a.x - b, a.y - b, a.z - b, a.w - b);
        public static int4 operator -(int a, int4 b) => new int4(a - b.x, a - b.y, a - b.z, a - b.w);
        public static int4 operator *(int4 a, int4 b) => new int4(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w);
        public static int4 operator *(int4 a, int b) => new int4(a.x * b, a.y * b, a.z * b, a.w * b);
        public static int4 operator *(int a, int4 b) => new int4(a * b.x, a * b.y, a * b.z, a * b.w);
        public static int4 operator /(int4 a, int4 b) => new int4(a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w);
        public static int4 operator /(int4 a, int b) => new int4(a.x / b, a.y / b, a.z / b, a.w / b);
        public static int4 operator /(int a, int4 b) => new int4(a / b.x, a / b.y, a / b.z, a / b.w);
        public static int4 operator %(int4 a, int4 b) => new int4(a.x % b.x, a.y % b.y, a.z % b.z, a.w % b.w);
        public static int4 operator %(int4 a, int b) => new int4(a.x % b, a.y % b, a.z % b, a.w % b);
        public static int4 operator %(int a, int4 b) => new int4(a % b.x, a % b.y, a % b.z, a % b.w);
        public static int4 operator -(int4 a) => new int4(-a.x, -a.y, -a.z, -a.w);
        public static int4 operator +(int4 a) => a;
        public static bool4 operator <(int4 a, int4 b) => new bool4(a.x < b.x, a.y < b.y, a.z < b.z, a.w < b.w);
        public static bool4 operator <(int4 a, int b) => new bool4(a.x < b, a.y < b, a.z < b, a.w < b);
        public static bool4 operator <(int a, int4 b) => new bool4(a < b.x, a < b.y, a < b.z, a < b.w);
        public static bool4 operator <=(int4 a, int4 b) => new bool4(a.x <= b.x, a.y <= b.y, a.z <= b.z, a.w <= b.w);
        public static bool4 operator <=(int4 a, int b) => new bool4(a.x <= b, a.y <= b, a.z <= b, a.w <= b);
        public static bool4 operator <=(int a, int4 b) => new bool4(a <= b.x, a <= b.y, a <= b.z, a <= b.w);
        public static bool4 operator >(int4 a, int4 b) => new bool4(a.x > b.x, a.y > b.y, a.z > b.z, a.w > b.w);
        public static bool4 operator >(int4 a, int b) => new bool4(a.x > b, a.y > b, a.z > b, a.w > b);
        public static bool4 operator >(int a, int4 b) => new bool4(a > b.x, a > b.y, a > b.z, a > b.w);
        public static bool4 operator >=(int4 a, int4 b) => new bool4(a.x >= b.x, a.y >= b.y, a.z >= b.z, a.w >= b.w);
        public static bool4 operator >=(int4 a, int b) => new bool4(a.x >= b, a.y >= b, a.z >= b, a.w >= b);
        public static bool4 operator >=(int a, int4 b) => new bool4(a >= b.x, a >= b.y, a >= b.z, a >= b.w);
        public static int4 operator &(int4 a, int4 b) => new int4(a.x & b.x, a.y & b.y, a.z & b.z, a.w & b.w);
        public static int4 operator |(int4 a, int4 b) => new int4(a.x | b.x, a.y | b.y, a.z | b.z, a.w | b.w);
        public static int4 operator ^(int4 a, int4 b) => new int4(a.x ^ b.x, a.y ^ b.y, a.z ^ b.z, a.w ^ b.w);
        public static int4 operator ~(int4 a) => new int4(~a.x, ~a.y, ~a.z, ~a.w);
        public static bool4 operator ==(int4 a, int4 b) => new bool4(a.x == b.x, a.y == b.y, a.z == b.z, a.w == b.w);
        public static bool4 operator ==(int4 a, int b) => new bool4(a.x == b, a.y == b, a.z == b, a.w == b);
        public static bool4 operator ==(int a, int4 b) => new bool4(a == b.x, a == b.y, a == b.z, a == b.w);
        public static bool4 operator !=(int4 a, int4 b) => new bool4(a.x != b.x, a.y != b.y, a.z != b.z, a.w != b.w);
        public static bool4 operator !=(int4 a, int b) => new bool4(a.x != b, a.y != b, a.z != b, a.w != b);
        public static bool4 operator !=(int a, int4 b) => new bool4(a != b.x, a != b.y, a != b.z, a != b.w);
        public int2 xy { get => new int2(x, y); set { x = value.x; y = value.y; } }
        public int2 yx { get => new int2(y, x); set { y = value.x; x = value.y; } }
        public int2 xz { get => new int2(x, z); set { x = value.x; z = value.y; } }
        public int2 yz { get => new int2(y, z); set { y = value.x; z = value.y; } }
        public int2 zx { get => new int2(z, x); set { z = value.x; x = value.y; } }
        public int2 zy { get => new int2(z, y); set { z = value.x; y = value.y; } }
        public int3 xyz { get => new int3(x, y, z); set { x = value.x; y = value.y; z = value.z; } }
        public int2 zw { get => new int2(z, w); set { z = value.x; w = value.y; } }
        public int2 xw { get => new int2(x, w); set { x = value.x; w = value.y; } }
        public int2 yw { get => new int2(y, w); set { y = value.x; w = value.y; } }
        public int this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : index == 3 ? w : w; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; if (index == 3) w = value; } }
        public bool Equals(int4 other) => x == other.x && y == other.y && z == other.z && w == other.w;
        public override bool Equals(object other) => other is int4 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode() ^ w.GetHashCode();
        public override string ToString() => $"int4({x}, {y}, {z}, {w})";
    }

    public struct float2 : System.IEquatable<float2>
    {
        public float x; public float y;
        public static readonly float2 zero;
        public float2(float x, float y) { this.x = x; this.y = y; }
        public float2(float v) { x = v; y = v; }
        public static implicit operator float2(float v) => new float2(v, v);
        public static implicit operator float2(int v) => new float2(v, v);
        public static implicit operator float2(int2 v) => new float2(v.x, v.y);
        public static explicit operator float2(double v) => new float2((float)v, (float)v);
        public static explicit operator float2(double2 v) => new float2((float)v.x, (float)v.y);
        public static implicit operator UnityEngine.Vector2(float2 v) => new UnityEngine.Vector2(v.x, v.y);
        public static implicit operator float2(UnityEngine.Vector2 v) => new float2(v.x, v.y);
        public static float2 operator +(float2 a, float2 b) => new float2(a.x + b.x, a.y + b.y);
        public static float2 operator +(float2 a, float b) => new float2(a.x + b, a.y + b);
        public static float2 operator +(float a, float2 b) => new float2(a + b.x, a + b.y);
        public static float2 operator -(float2 a, float2 b) => new float2(a.x - b.x, a.y - b.y);
        public static float2 operator -(float2 a, float b) => new float2(a.x - b, a.y - b);
        public static float2 operator -(float a, float2 b) => new float2(a - b.x, a - b.y);
        public static float2 operator *(float2 a, float2 b) => new float2(a.x * b.x, a.y * b.y);
        public static float2 operator *(float2 a, float b) => new float2(a.x * b, a.y * b);
        public static float2 operator *(float a, float2 b) => new float2(a * b.x, a * b.y);
        public static float2 operator /(float2 a, float2 b) => new float2(a.x / b.x, a.y / b.y);
        public static float2 operator /(float2 a, float b) => new float2(a.x / b, a.y / b);
        public static float2 operator /(float a, float2 b) => new float2(a / b.x, a / b.y);
        public static float2 operator %(float2 a, float2 b) => new float2(a.x % b.x, a.y % b.y);
        public static float2 operator %(float2 a, float b) => new float2(a.x % b, a.y % b);
        public static float2 operator %(float a, float2 b) => new float2(a % b.x, a % b.y);
        public static float2 operator -(float2 a) => new float2(-a.x, -a.y);
        public static float2 operator +(float2 a) => a;
        public static bool2 operator <(float2 a, float2 b) => new bool2(a.x < b.x, a.y < b.y);
        public static bool2 operator <(float2 a, float b) => new bool2(a.x < b, a.y < b);
        public static bool2 operator <(float a, float2 b) => new bool2(a < b.x, a < b.y);
        public static bool2 operator <=(float2 a, float2 b) => new bool2(a.x <= b.x, a.y <= b.y);
        public static bool2 operator <=(float2 a, float b) => new bool2(a.x <= b, a.y <= b);
        public static bool2 operator <=(float a, float2 b) => new bool2(a <= b.x, a <= b.y);
        public static bool2 operator >(float2 a, float2 b) => new bool2(a.x > b.x, a.y > b.y);
        public static bool2 operator >(float2 a, float b) => new bool2(a.x > b, a.y > b);
        public static bool2 operator >(float a, float2 b) => new bool2(a > b.x, a > b.y);
        public static bool2 operator >=(float2 a, float2 b) => new bool2(a.x >= b.x, a.y >= b.y);
        public static bool2 operator >=(float2 a, float b) => new bool2(a.x >= b, a.y >= b);
        public static bool2 operator >=(float a, float2 b) => new bool2(a >= b.x, a >= b.y);
        public static bool2 operator ==(float2 a, float2 b) => new bool2(a.x == b.x, a.y == b.y);
        public static bool2 operator ==(float2 a, float b) => new bool2(a.x == b, a.y == b);
        public static bool2 operator ==(float a, float2 b) => new bool2(a == b.x, a == b.y);
        public static bool2 operator !=(float2 a, float2 b) => new bool2(a.x != b.x, a.y != b.y);
        public static bool2 operator !=(float2 a, float b) => new bool2(a.x != b, a.y != b);
        public static bool2 operator !=(float a, float2 b) => new bool2(a != b.x, a != b.y);
        public float2 yx { get => new float2(y, x); set { y = value.x; x = value.y; } }
        public float this[int index] { get => index == 0 ? x : index == 1 ? y : y; set { if (index == 0) x = value; if (index == 1) y = value; } }
        public bool Equals(float2 other) => x == other.x && y == other.y;
        public override bool Equals(object other) => other is float2 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode();
        public override string ToString() => $"float2({x}, {y})";
    }

    public struct float3 : System.IEquatable<float3>
    {
        public float x; public float y; public float z;
        public static readonly float3 zero;
        public float3(float x, float y, float z) { this.x = x; this.y = y; this.z = z; }
        public float3(float v) { x = v; y = v; z = v; }
        public float3(float2 xy, float z) { x = xy.x; y = xy.y; this.z = z; }
        public float3(float x, float2 yz) { this.x = x; y = yz.x; z = yz.y; }
        public static implicit operator float3(float v) => new float3(v, v, v);
        public static implicit operator float3(int v) => new float3(v, v, v);
        public static implicit operator float3(int3 v) => new float3(v.x, v.y, v.z);
        public static explicit operator float3(double v) => new float3((float)v, (float)v, (float)v);
        public static explicit operator float3(double3 v) => new float3((float)v.x, (float)v.y, (float)v.z);
        public static implicit operator UnityEngine.Vector3(float3 v) => new UnityEngine.Vector3(v.x, v.y, v.z);
        public static implicit operator float3(UnityEngine.Vector3 v) => new float3(v.x, v.y, v.z);
        public static float3 operator +(float3 a, float3 b) => new float3(a.x + b.x, a.y + b.y, a.z + b.z);
        public static float3 operator +(float3 a, float b) => new float3(a.x + b, a.y + b, a.z + b);
        public static float3 operator +(float a, float3 b) => new float3(a + b.x, a + b.y, a + b.z);
        public static float3 operator -(float3 a, float3 b) => new float3(a.x - b.x, a.y - b.y, a.z - b.z);
        public static float3 operator -(float3 a, float b) => new float3(a.x - b, a.y - b, a.z - b);
        public static float3 operator -(float a, float3 b) => new float3(a - b.x, a - b.y, a - b.z);
        public static float3 operator *(float3 a, float3 b) => new float3(a.x * b.x, a.y * b.y, a.z * b.z);
        public static float3 operator *(float3 a, float b) => new float3(a.x * b, a.y * b, a.z * b);
        public static float3 operator *(float a, float3 b) => new float3(a * b.x, a * b.y, a * b.z);
        public static float3 operator /(float3 a, float3 b) => new float3(a.x / b.x, a.y / b.y, a.z / b.z);
        public static float3 operator /(float3 a, float b) => new float3(a.x / b, a.y / b, a.z / b);
        public static float3 operator /(float a, float3 b) => new float3(a / b.x, a / b.y, a / b.z);
        public static float3 operator %(float3 a, float3 b) => new float3(a.x % b.x, a.y % b.y, a.z % b.z);
        public static float3 operator %(float3 a, float b) => new float3(a.x % b, a.y % b, a.z % b);
        public static float3 operator %(float a, float3 b) => new float3(a % b.x, a % b.y, a % b.z);
        public static float3 operator -(float3 a) => new float3(-a.x, -a.y, -a.z);
        public static float3 operator +(float3 a) => a;
        public static bool3 operator <(float3 a, float3 b) => new bool3(a.x < b.x, a.y < b.y, a.z < b.z);
        public static bool3 operator <(float3 a, float b) => new bool3(a.x < b, a.y < b, a.z < b);
        public static bool3 operator <(float a, float3 b) => new bool3(a < b.x, a < b.y, a < b.z);
        public static bool3 operator <=(float3 a, float3 b) => new bool3(a.x <= b.x, a.y <= b.y, a.z <= b.z);
        public static bool3 operator <=(float3 a, float b) => new bool3(a.x <= b, a.y <= b, a.z <= b);
        public static bool3 operator <=(float a, float3 b) => new bool3(a <= b.x, a <= b.y, a <= b.z);
        public static bool3 operator >(float3 a, float3 b) => new bool3(a.x > b.x, a.y > b.y, a.z > b.z);
        public static bool3 operator >(float3 a, float b) => new bool3(a.x > b, a.y > b, a.z > b);
        public static bool3 operator >(float a, float3 b) => new bool3(a > b.x, a > b.y, a > b.z);
        public static bool3 operator >=(float3 a, float3 b) => new bool3(a.x >= b.x, a.y >= b.y, a.z >= b.z);
        public static bool3 operator >=(float3 a, float b) => new bool3(a.x >= b, a.y >= b, a.z >= b);
        public static bool3 operator >=(float a, float3 b) => new bool3(a >= b.x, a >= b.y, a >= b.z);
        public static bool3 operator ==(float3 a, float3 b) => new bool3(a.x == b.x, a.y == b.y, a.z == b.z);
        public static bool3 operator ==(float3 a, float b) => new bool3(a.x == b, a.y == b, a.z == b);
        public static bool3 operator ==(float a, float3 b) => new bool3(a == b.x, a == b.y, a == b.z);
        public static bool3 operator !=(float3 a, float3 b) => new bool3(a.x != b.x, a.y != b.y, a.z != b.z);
        public static bool3 operator !=(float3 a, float b) => new bool3(a.x != b, a.y != b, a.z != b);
        public static bool3 operator !=(float a, float3 b) => new bool3(a != b.x, a != b.y, a != b.z);
        public float2 xy { get => new float2(x, y); set { x = value.x; y = value.y; } }
        public float2 yx { get => new float2(y, x); set { y = value.x; x = value.y; } }
        public float2 xz { get => new float2(x, z); set { x = value.x; z = value.y; } }
        public float2 yz { get => new float2(y, z); set { y = value.x; z = value.y; } }
        public float2 zx { get => new float2(z, x); set { z = value.x; x = value.y; } }
        public float2 zy { get => new float2(z, y); set { z = value.x; y = value.y; } }
        public float this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : z; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; } }
        public bool Equals(float3 other) => x == other.x && y == other.y && z == other.z;
        public override bool Equals(object other) => other is float3 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode();
        public override string ToString() => $"float3({x}, {y}, {z})";
    }

    public struct float4 : System.IEquatable<float4>
    {
        public float x; public float y; public float z; public float w;
        public static readonly float4 zero;
        public float4(float x, float y, float z, float w) { this.x = x; this.y = y; this.z = z; this.w = w; }
        public float4(float v) { x = v; y = v; z = v; w = v; }
        public float4(float3 xyz, float w) { x = xyz.x; y = xyz.y; z = xyz.z; this.w = w; }
        public float4(float2 xy, float2 zw) { x = xy.x; y = xy.y; z = zw.x; w = zw.y; }
        public float4(float2 xy, float z, float w) { x = xy.x; y = xy.y; this.z = z; this.w = w; }
        public static implicit operator float4(float v) => new float4(v, v, v, v);
        public static implicit operator float4(int v) => new float4(v, v, v, v);
        public static implicit operator float4(int4 v) => new float4(v.x, v.y, v.z, v.w);
        public static explicit operator float4(double v) => new float4((float)v, (float)v, (float)v, (float)v);
        public static explicit operator float4(double4 v) => new float4((float)v.x, (float)v.y, (float)v.z, (float)v.w);
        public static implicit operator UnityEngine.Vector4(float4 v) => new UnityEngine.Vector4(v.x, v.y, v.z, v.w);
        public static implicit operator float4(UnityEngine.Vector4 v) => new float4(v.x, v.y, v.z, v.w);
        public static float4 operator +(float4 a, float4 b) => new float4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w);
        public static float4 operator +(float4 a, float b) => new float4(a.x + b, a.y + b, a.z + b, a.w + b);
        public static float4 operator +(float a, float4 b) => new float4(a + b.x, a + b.y, a + b.z, a + b.w);
        public static float4 operator -(float4 a, float4 b) => new float4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w);
        public static float4 operator -(float4 a, float b) => new float4(a.x - b, a.y - b, a.z - b, a.w - b);
        public static float4 operator -(float a, float4 b) => new float4(a - b.x, a - b.y, a - b.z, a - b.w);
        public static float4 operator *(float4 a, float4 b) => new float4(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w);
        public static float4 operator *(float4 a, float b) => new float4(a.x * b, a.y * b, a.z * b, a.w * b);
        public static float4 operator *(float a, float4 b) => new float4(a * b.x, a * b.y, a * b.z, a * b.w);
        public static float4 operator /(float4 a, float4 b) => new float4(a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w);
        public static float4 operator /(float4 a, float b) => new float4(a.x / b, a.y / b, a.z / b, a.w / b);
        public static float4 operator /(float a, float4 b) => new float4(a / b.x, a / b.y, a / b.z, a / b.w);
        public static float4 operator %(float4 a, float4 b) => new float4(a.x % b.x, a.y % b.y, a.z % b.z, a.w % b.w);
        public static float4 operator %(float4 a, float b) => new float4(a.x % b, a.y % b, a.z % b, a.w % b);
        public static float4 operator %(float a, float4 b) => new float4(a % b.x, a % b.y, a % b.z, a % b.w);
        public static float4 operator -(float4 a) => new float4(-a.x, -a.y, -a.z, -a.w);
        public static float4 operator +(float4 a) => a;
        public static bool4 operator <(float4 a, float4 b) => new bool4(a.x < b.x, a.y < b.y, a.z < b.z, a.w < b.w);
        public static bool4 operator <(float4 a, float b) => new bool4(a.x < b, a.y < b, a.z < b, a.w < b);
        public static bool4 operator <(float a, float4 b) => new bool4(a < b.x, a < b.y, a < b.z, a < b.w);
        public static bool4 operator <=(float4 a, float4 b) => new bool4(a.x <= b.x, a.y <= b.y, a.z <= b.z, a.w <= b.w);
        public static bool4 operator <=(float4 a, float b) => new bool4(a.x <= b, a.y <= b, a.z <= b, a.w <= b);
        public static bool4 operator <=(float a, float4 b) => new bool4(a <= b.x, a <= b.y, a <= b.z, a <= b.w);
        public static bool4 operator >(float4 a, float4 b) => new bool4(a.x > b.x, a.y > b.y, a.z > b.z, a.w > b.w);
        public static bool4 operator >(float4 a, float b) => new bool4(a.x > b, a.y > b, a.z > b, a.w > b);
        public static bool4 operator >(float a, float4 b) => new bool4(a > b.x, a > b.y, a > b.z, a > b.w);
        public static bool4 operator >=(float4 a, float4 b) => new bool4(a.x >= b.x, a.y >= b.y, a.z >= b.z, a.w >= b.w);
        public static bool4 operator >=(float4 a, float b) => new bool4(a.x >= b, a.y >= b, a.z >= b, a.w >= b);
        public static bool4 operator >=(float a, float4 b) => new bool4(a >= b.x, a >= b.y, a >= b.z, a >= b.w);
        public static bool4 operator ==(float4 a, float4 b) => new bool4(a.x == b.x, a.y == b.y, a.z == b.z, a.w == b.w);
        public static bool4 operator ==(float4 a, float b) => new bool4(a.x == b, a.y == b, a.z == b, a.w == b);
        public static bool4 operator ==(float a, float4 b) => new bool4(a == b.x, a == b.y, a == b.z, a == b.w);
        public static bool4 operator !=(float4 a, float4 b) => new bool4(a.x != b.x, a.y != b.y, a.z != b.z, a.w != b.w);
        public static bool4 operator !=(float4 a, float b) => new bool4(a.x != b, a.y != b, a.z != b, a.w != b);
        public static bool4 operator !=(float a, float4 b) => new bool4(a != b.x, a != b.y, a != b.z, a != b.w);
        public float2 xy { get => new float2(x, y); set { x = value.x; y = value.y; } }
        public float2 yx { get => new float2(y, x); set { y = value.x; x = value.y; } }
        public float2 xz { get => new float2(x, z); set { x = value.x; z = value.y; } }
        public float2 yz { get => new float2(y, z); set { y = value.x; z = value.y; } }
        public float2 zx { get => new float2(z, x); set { z = value.x; x = value.y; } }
        public float2 zy { get => new float2(z, y); set { z = value.x; y = value.y; } }
        public float3 xyz { get => new float3(x, y, z); set { x = value.x; y = value.y; z = value.z; } }
        public float2 zw { get => new float2(z, w); set { z = value.x; w = value.y; } }
        public float2 xw { get => new float2(x, w); set { x = value.x; w = value.y; } }
        public float2 yw { get => new float2(y, w); set { y = value.x; w = value.y; } }
        public float this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : index == 3 ? w : w; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; if (index == 3) w = value; } }
        public bool Equals(float4 other) => x == other.x && y == other.y && z == other.z && w == other.w;
        public override bool Equals(object other) => other is float4 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode() ^ w.GetHashCode();
        public override string ToString() => $"float4({x}, {y}, {z}, {w})";
    }

    public struct double2 : System.IEquatable<double2>
    {
        public double x; public double y;
        public static readonly double2 zero;
        public double2(double x, double y) { this.x = x; this.y = y; }
        public double2(double v) { x = v; y = v; }
        public static implicit operator double2(double v) => new double2(v, v);
        public static implicit operator double2(float v) => new double2(v, v);
        public static implicit operator double2(int v) => new double2(v, v);
        public static implicit operator double2(float2 v) => new double2(v.x, v.y);
        public static implicit operator double2(int2 v) => new double2(v.x, v.y);
        public static double2 operator +(double2 a, double2 b) => new double2(a.x + b.x, a.y + b.y);
        public static double2 operator +(double2 a, double b) => new double2(a.x + b, a.y + b);
        public static double2 operator +(double a, double2 b) => new double2(a + b.x, a + b.y);
        public static double2 operator -(double2 a, double2 b) => new double2(a.x - b.x, a.y - b.y);
        public static double2 operator -(double2 a, double b) => new double2(a.x - b, a.y - b);
        public static double2 operator -(double a, double2 b) => new double2(a - b.x, a - b.y);
        public static double2 operator *(double2 a, double2 b) => new double2(a.x * b.x, a.y * b.y);
        public static double2 operator *(double2 a, double b) => new double2(a.x * b, a.y * b);
        public static double2 operator *(double a, double2 b) => new double2(a * b.x, a * b.y);
        public static double2 operator /(double2 a, double2 b) => new double2(a.x / b.x, a.y / b.y);
        public static double2 operator /(double2 a, double b) => new double2(a.x / b, a.y / b);
        public static double2 operator /(double a, double2 b) => new double2(a / b.x, a / b.y);
        public static double2 operator %(double2 a, double2 b) => new double2(a.x % b.x, a.y % b.y);
        public static double2 operator %(double2 a, double b) => new double2(a.x % b, a.y % b);
        public static double2 operator %(double a, double2 b) => new double2(a % b.x, a % b.y);
        public static double2 operator -(double2 a) => new double2(-a.x, -a.y);
        public static double2 operator +(double2 a) => a;
        public static bool2 operator <(double2 a, double2 b) => new bool2(a.x < b.x, a.y < b.y);
        public static bool2 operator <(double2 a, double b) => new bool2(a.x < b, a.y < b);
        public static bool2 operator <(double a, double2 b) => new bool2(a < b.x, a < b.y);
        public static bool2 operator <=(double2 a, double2 b) => new bool2(a.x <= b.x, a.y <= b.y);
        public static bool2 operator <=(double2 a, double b) => new bool2(a.x <= b, a.y <= b);
        public static bool2 operator <=(double a, double2 b) => new bool2(a <= b.x, a <= b.y);
        public static bool2 operator >(double2 a, double2 b) => new bool2(a.x > b.x, a.y > b.y);
        public static bool2 operator >(double2 a, double b) => new bool2(a.x > b, a.y > b);
        public static bool2 operator >(double a, double2 b) => new bool2(a > b.x, a > b.y);
        public static bool2 operator >=(double2 a, double2 b) => new bool2(a.x >= b.x, a.y >= b.y);
        public static bool2 operator >=(double2 a, double b) => new bool2(a.x >= b, a.y >= b);
        public static bool2 operator >=(double a, double2 b) => new bool2(a >= b.x, a >= b.y);
        public static bool2 operator ==(double2 a, double2 b) => new bool2(a.x == b.x, a.y == b.y);
        public static bool2 operator ==(double2 a, double b) => new bool2(a.x == b, a.y == b);
        public static bool2 operator ==(double a, double2 b) => new bool2(a == b.x, a == b.y);
        public static bool2 operator !=(double2 a, double2 b) => new bool2(a.x != b.x, a.y != b.y);
        public static bool2 operator !=(double2 a, double b) => new bool2(a.x != b, a.y != b);
        public static bool2 operator !=(double a, double2 b) => new bool2(a != b.x, a != b.y);
        public double2 yx { get => new double2(y, x); set { y = value.x; x = value.y; } }
        public double this[int index] { get => index == 0 ? x : index == 1 ? y : y; set { if (index == 0) x = value; if (index == 1) y = value; } }
        public bool Equals(double2 other) => x == other.x && y == other.y;
        public override bool Equals(object other) => other is double2 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode();
        public override string ToString() => $"double2({x}, {y})";
    }

    public struct double3 : System.IEquatable<double3>
    {
        public double x; public double y; public double z;
        public static readonly double3 zero;
        public double3(double x, double y, double z) { this.x = x; this.y = y; this.z = z; }
        public double3(double v) { x = v; y = v; z = v; }
        public double3(double2 xy, double z) { x = xy.x; y = xy.y; this.z = z; }
        public double3(double x, double2 yz) { this.x = x; y = yz.x; z = yz.y; }
        public static implicit operator double3(double v) => new double3(v, v, v);
        public static implicit operator double3(float v) => new double3(v, v, v);
        public static implicit operator double3(int v) => new double3(v, v, v);
        public static implicit operator double3(float3 v) => new double3(v.x, v.y, v.z);
        public static implicit operator double3(int3 v) => new double3(v.x, v.y, v.z);
        public static double3 operator +(double3 a, double3 b) => new double3(a.x + b.x, a.y + b.y, a.z + b.z);
        public static double3 operator +(double3 a, double b) => new double3(a.x + b, a.y + b, a.z + b);
        public static double3 operator +(double a, double3 b) => new double3(a + b.x, a + b.y, a + b.z);
        public static double3 operator -(double3 a, double3 b) => new double3(a.x - b.x, a.y - b.y, a.z - b.z);
        public static double3 operator -(double3 a, double b) => new double3(a.x - b, a.y - b, a.z - b);
        public static double3 operator -(double a, double3 b) => new double3(a - b.x, a - b.y, a - b.z);
        public static double3 operator *(double3 a, double3 b) => new double3(a.x * b.x, a.y * b.y, a.z * b.z);
        public static double3 operator *(double3 a, double b) => new double3(a.x * b, a.y * b, a.z * b);
        public static double3 operator *(double a, double3 b) => new double3(a * b.x, a * b.y, a * b.z);
        public static double3 operator /(double3 a, double3 b) => new double3(a.x / b.x, a.y / b.y, a.z / b.z);
        public static double3 operator /(double3 a, double b) => new double3(a.x / b, a.y / b, a.z / b);
        public static double3 operator /(double a, double3 b) => new double3(a / b.x, a / b.y, a / b.z);
        public static double3 operator %(double3 a, double3 b) => new double3(a.x % b.x, a.y % b.y, a.z % b.z);
        public static double3 operator %(double3 a, double b) => new double3(a.x % b, a.y % b, a.z % b);
        public static double3 operator %(double a, double3 b) => new double3(a % b.x, a % b.y, a % b.z);
        public static double3 operator -(double3 a) => new double3(-a.x, -a.y, -a.z);
        public static double3 operator +(double3 a) => a;
        public static bool3 operator <(double3 a, double3 b) => new bool3(a.x < b.x, a.y < b.y, a.z < b.z);
        public static bool3 operator <(double3 a, double b) => new bool3(a.x < b, a.y < b, a.z < b);
        public static bool3 operator <(double a, double3 b) => new bool3(a < b.x, a < b.y, a < b.z);
        public static bool3 operator <=(double3 a, double3 b) => new bool3(a.x <= b.x, a.y <= b.y, a.z <= b.z);
        public static bool3 operator <=(double3 a, double b) => new bool3(a.x <= b, a.y <= b, a.z <= b);
        public static bool3 operator <=(double a, double3 b) => new bool3(a <= b.x, a <= b.y, a <= b.z);
        public static bool3 operator >(double3 a, double3 b) => new bool3(a.x > b.x, a.y > b.y, a.z > b.z);
        public static bool3 operator >(double3 a, double b) => new bool3(a.x > b, a.y > b, a.z > b);
        public static bool3 operator >(double a, double3 b) => new bool3(a > b.x, a > b.y, a > b.z);
        public static bool3 operator >=(double3 a, double3 b) => new bool3(a.x >= b.x, a.y >= b.y, a.z >= b.z);
        public static bool3 operator >=(double3 a, double b) => new bool3(a.x >= b, a.y >= b, a.z >= b);
        public static bool3 operator >=(double a, double3 b) => new bool3(a >= b.x, a >= b.y, a >= b.z);
        public static bool3 operator ==(double3 a, double3 b) => new bool3(a.x == b.x, a.y == b.y, a.z == b.z);
        public static bool3 operator ==(double3 a, double b) => new bool3(a.x == b, a.y == b, a.z == b);
        public static bool3 operator ==(double a, double3 b) => new bool3(a == b.x, a == b.y, a == b.z);
        public static bool3 operator !=(double3 a, double3 b) => new bool3(a.x != b.x, a.y != b.y, a.z != b.z);
        public static bool3 operator !=(double3 a, double b) => new bool3(a.x != b, a.y != b, a.z != b);
        public static bool3 operator !=(double a, double3 b) => new bool3(a != b.x, a != b.y, a != b.z);
        public double2 xy { get => new double2(x, y); set { x = value.x; y = value.y; } }
        public double2 yx { get => new double2(y, x); set { y = value.x; x = value.y; } }
        public double2 xz { get => new double2(x, z); set { x = value.x; z = value.y; } }
        public double2 yz { get => new double2(y, z); set { y = value.x; z = value.y; } }
        public double2 zx { get => new double2(z, x); set { z = value.x; x = value.y; } }
        public double2 zy { get => new double2(z, y); set { z = value.x; y = value.y; } }
        public double this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : z; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; } }
        public bool Equals(double3 other) => x == other.x && y == other.y && z == other.z;
        public override bool Equals(object other) => other is double3 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode();
        public override string ToString() => $"double3({x}, {y}, {z})";
    }

    public struct double4 : System.IEquatable<double4>
    {
        public double x; public double y; public double z; public double w;
        public static readonly double4 zero;
        public double4(double x, double y, double z, double w) { this.x = x; this.y = y; this.z = z; this.w = w; }
        public double4(double v) { x = v; y = v; z = v; w = v; }
        public double4(double3 xyz, double w) { x = xyz.x; y = xyz.y; z = xyz.z; this.w = w; }
        public double4(double2 xy, double2 zw) { x = xy.x; y = xy.y; z = zw.x; w = zw.y; }
        public double4(double2 xy, double z, double w) { x = xy.x; y = xy.y; this.z = z; this.w = w; }
        public static implicit operator double4(double v) => new double4(v, v, v, v);
        public static implicit operator double4(float v) => new double4(v, v, v, v);
        public static implicit operator double4(int v) => new double4(v, v, v, v);
        public static implicit operator double4(float4 v) => new double4(v.x, v.y, v.z, v.w);
        public static implicit operator double4(int4 v) => new double4(v.x, v.y, v.z, v.w);
        public static double4 operator +(double4 a, double4 b) => new double4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w);
        public static double4 operator +(double4 a, double b) => new double4(a.x + b, a.y + b, a.z + b, a.w + b);
        public static double4 operator +(double a, double4 b) => new double4(a + b.x, a + b.y, a + b.z, a + b.w);
        public static double4 operator -(double4 a, double4 b) => new double4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w);
        public static double4 operator -(double4 a, double b) => new double4(a.x - b, a.y - b, a.z - b, a.w - b);
        public static double4 operator -(double a, double4 b) => new double4(a - b.x, a - b.y, a - b.z, a - b.w);
        public static double4 operator *(double4 a, double4 b) => new double4(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w);
        public static double4 operator *(double4 a, double b) => new double4(a.x * b, a.y * b, a.z * b, a.w * b);
        public static double4 operator *(double a, double4 b) => new double4(a * b.x, a * b.y, a * b.z, a * b.w);
        public static double4 operator /(double4 a, double4 b) => new double4(a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w);
        public static double4 operator /(double4 a, double b) => new double4(a.x / b, a.y / b, a.z / b, a.w / b);
        public static double4 operator /(double a, double4 b) => new double4(a / b.x, a / b.y, a / b.z, a / b.w);
        public static double4 operator %(double4 a, double4 b) => new double4(a.x % b.x, a.y % b.y, a.z % b.z, a.w % b.w);
        public static double4 operator %(double4 a, double b) => new double4(a.x % b, a.y % b, a.z % b, a.w % b);
        public static double4 operator %(double a, double4 b) => new double4(a % b.x, a % b.y, a % b.z, a % b.w);
        public static double4 operator -(double4 a) => new double4(-a.x, -a.y, -a.z, -a.w);
        public static double4 operator +(double4 a) => a;
        public static bool4 operator <(double4 a, double4 b) => new bool4(a.x < b.x, a.y < b.y, a.z < b.z, a.w < b.w);
        public static bool4 operator <(double4 a, double b) => new bool4(a.x < b, a.y < b, a.z < b, a.w < b);
        public static bool4 operator <(double a, double4 b) => new bool4(a < b.x, a < b.y, a < b.z, a < b.w);
        public static bool4 operator <=(double4 a, double4 b) => new bool4(a.x <= b.x, a.y <= b.y, a.z <= b.z, a.w <= b.w);
        public static bool4 operator <=(double4 a, double b) => new bool4(a.x <= b, a.y <= b, a.z <= b, a.w <= b);
        public static bool4 operator <=(double a, double4 b) => new bool4(a <= b.x, a <= b.y, a <= b.z, a <= b.w);
        public static bool4 operator >(double4 a, double4 b) => new bool4(a.x > b.x, a.y > b.y, a.z > b.z, a.w > b.w);
        public static bool4 operator >(double4 a, double b) => new bool4(a.x > b, a.y > b, a.z > b, a.w > b);
        public static bool4 operator >(double a, double4 b) => new bool4(a > b.x, a > b.y, a > b.z, a > b.w);
        public static bool4 operator >=(double4 a, double4 b) => new bool4(a.x >= b.x, a.y >= b.y, a.z >= b.z, a.w >= b.w);
        public static bool4 operator >=(double4 a, double b) => new bool4(a.x >= b, a.y >= b, a.z >= b, a.w >= b);
        public static bool4 operator >=(double a, double4 b) => new bool4(a >= b.x, a >= b.y, a >= b.z, a >= b.w);
        public static bool4 operator ==(double4 a, double4 b) => new bool4(a.x == b.x, a.y == b.y, a.z == b.z, a.w == b.w);
        public static bool4 operator ==(double4 a, double b) => new bool4(a.x == b, a.y == b, a.z == b, a.w == b);
        public static bool4 operator ==(double a, double4 b) => new bool4(a == b.x, a == b.y, a == b.z, a == b.w);
        public static bool4 operator !=(double4 a, double4 b) => new bool4(a.x != b.x, a.y != b.y, a.z != b.z, a.w != b.w);
        public static bool4 operator !=(double4 a, double b) => new bool4(a.x != b, a.y != b, a.z != b, a.w != b);
        public static bool4 operator !=(double a, double4 b) => new bool4(a != b.x, a != b.y, a != b.z, a != b.w);
        public double2 xy { get => new double2(x, y); set { x = value.x; y = value.y; } }
        public double2 yx { get => new double2(y, x); set { y = value.x; x = value.y; } }
        public double2 xz { get => new double2(x, z); set { x = value.x; z = value.y; } }
        public double2 yz { get => new double2(y, z); set { y = value.x; z = value.y; } }
        public double2 zx { get => new double2(z, x); set { z = value.x; x = value.y; } }
        public double2 zy { get => new double2(z, y); set { z = value.x; y = value.y; } }
        public double3 xyz { get => new double3(x, y, z); set { x = value.x; y = value.y; z = value.z; } }
        public double2 zw { get => new double2(z, w); set { z = value.x; w = value.y; } }
        public double2 xw { get => new double2(x, w); set { x = value.x; w = value.y; } }
        public double2 yw { get => new double2(y, w); set { y = value.x; w = value.y; } }
        public double this[int index] { get => index == 0 ? x : index == 1 ? y : index == 2 ? z : index == 3 ? w : w; set { if (index == 0) x = value; if (index == 1) y = value; if (index == 2) z = value; if (index == 3) w = value; } }
        public bool Equals(double4 other) => x == other.x && y == other.y && z == other.z && w == other.w;
        public override bool Equals(object other) => other is double4 v && Equals(v);
        public override int GetHashCode() => x.GetHashCode() ^ y.GetHashCode() ^ z.GetHashCode() ^ w.GetHashCode();
        public override string ToString() => $"double4({x}, {y}, {z}, {w})";
    }

    public struct float2x2
    {
        public float2 c0; public float2 c1;
        public static readonly float2x2 identity = new float2x2(new float2(1, 0), new float2(0, 1));
        public static readonly float2x2 zero;
        public float2x2(float2 c0, float2 c1) { this.c0 = c0; this.c1 = c1; }
        public float2x2(float m00, float m01, float m10, float m11) { c0 = new float2(m00, m10); c1 = new float2(m01, m11); }
        public float2x2(float v) { c0 = v; c1 = v; }
        public static float2x2 operator +(float2x2 a, float2x2 b) => new float2x2(a.c0 + b.c0, a.c1 + b.c1);
        public static float2x2 operator +(float2x2 a, float b) => new float2x2(a.c0 + b, a.c1 + b);
        public static float2x2 operator +(float a, float2x2 b) => new float2x2(a + b.c0, a + b.c1);
        public static float2x2 operator -(float2x2 a, float2x2 b) => new float2x2(a.c0 - b.c0, a.c1 - b.c1);
        public static float2x2 operator -(float2x2 a, float b) => new float2x2(a.c0 - b, a.c1 - b);
        public static float2x2 operator -(float a, float2x2 b) => new float2x2(a - b.c0, a - b.c1);
        public static float2x2 operator *(float2x2 a, float2x2 b) => new float2x2(a.c0 * b.c0, a.c1 * b.c1);
        public static float2x2 operator *(float2x2 a, float b) => new float2x2(a.c0 * b, a.c1 * b);
        public static float2x2 operator *(float a, float2x2 b) => new float2x2(a * b.c0, a * b.c1);
        public static float2x2 operator /(float2x2 a, float2x2 b) => new float2x2(a.c0 / b.c0, a.c1 / b.c1);
        public static float2x2 operator /(float2x2 a, float b) => new float2x2(a.c0 / b, a.c1 / b);
        public static float2x2 operator /(float a, float2x2 b) => new float2x2(a / b.c0, a / b.c1);
        public static float2x2 operator -(float2x2 a) => new float2x2(-a.c0, -a.c1);
        public float2 this[int index] { get => index == 0 ? c0 : index == 1 ? c1 : c1; set { if (index == 0) c0 = value; if (index == 1) c1 = value; } }
    }

    public struct float3x3
    {
        public float3 c0; public float3 c1; public float3 c2;
        public static readonly float3x3 identity = new float3x3(new float3(1, 0, 0), new float3(0, 1, 0), new float3(0, 0, 1));
        public static readonly float3x3 zero;
        public float3x3(float3 c0, float3 c1, float3 c2) { this.c0 = c0; this.c1 = c1; this.c2 = c2; }
        public float3x3(float m00, float m01, float m02, float m10, float m11, float m12, float m20, float m21, float m22) { c0 = new float3(m00, m10, m20); c1 = new float3(m01, m11, m21); c2 = new float3(m02, m12, m22); }
        public float3x3(float v) { c0 = v; c1 = v; c2 = v; }
        public float3x3(quaternion q) { c0 = default; c1 = default; c2 = default; }
        public static float3x3 operator +(float3x3 a, float3x3 b) => new float3x3(a.c0 + b.c0, a.c1 + b.c1, a.c2 + b.c2);
        public static float3x3 operator +(float3x3 a, float b) => new float3x3(a.c0 + b, a.c1 + b, a.c2 + b);
        public static float3x3 operator +(float a, float3x3 b) => new float3x3(a + b.c0, a + b.c1, a + b.c2);
        public static float3x3 operator -(float3x3 a, float3x3 b) => new float3x3(a.c0 - b.c0, a.c1 - b.c1, a.c2 - b.c2);
        public static float3x3 operator -(float3x3 a, float b) => new float3x3(a.c0 - b, a.c1 - b, a.c2 - b);
        public static float3x3 operator -(float a, float3x3 b) => new float3x3(a - b.c0, a - b.c1, a - b.c2);
        public static float3x3 operator *(float3x3 a, float3x3 b) => new float3x3(a.c0 * b.c0, a.c1 * b.c1, a.c2 * b.c2);
        public static float3x3 operator *(float3x3 a, float b) => new float3x3(a.c0 * b, a.c1 * b, a.c2 * b);
        public static float3x3 operator *(float a, float3x3 b) => new float3x3(a * b.c0, a * b.c1, a * b.c2);
        public static float3x3 operator /(float3x3 a, float3x3 b) => new float3x3(a.c0 / b.c0, a.c1 / b.c1, a.c2 / b.c2);
        public static float3x3 operator /(float3x3 a, float b) => new float3x3(a.c0 / b, a.c1 / b, a.c2 / b);
        public static float3x3 operator /(float a, float3x3 b) => new float3x3(a / b.c0, a / b.c1, a / b.c2);
        public static float3x3 operator -(float3x3 a) => new float3x3(-a.c0, -a.c1, -a.c2);
        public float3 this[int index] { get => index == 0 ? c0 : index == 1 ? c1 : index == 2 ? c2 : c2; set { if (index == 0) c0 = value; if (index == 1) c1 = value; if (index == 2) c2 = value; } }
    }

    public struct float4x4
    {
        public float4 c0; public float4 c1; public float4 c2; public float4 c3;
        public static readonly float4x4 identity = new float4x4(new float4(1, 0, 0, 0), new float4(0, 1, 0, 0), new float4(0, 0, 1, 0), new float4(0, 0, 0, 1));
        public static readonly float4x4 zero;
        public float4x4(float4 c0, float4 c1, float4 c2, float4 c3) { this.c0 = c0; this.c1 = c1; this.c2 = c2; this.c3 = c3; }
        public float4x4(float m00, float m01, float m02, float m03, float m10, float m11, float m12, float m13, float m20, float m21, float m22, float m23, float m30, float m31, float m32, float m33) { c0 = new float4(m00, m10, m20, m30); c1 = new float4(m01, m11, m21, m31); c2 = new float4(m02, m12, m22, m32); c3 = new float4(m03, m13, m23, m33); }
        public float4x4(float v) { c0 = v; c1 = v; c2 = v; c3 = v; }
        public float4x4(quaternion rotation, float3 translation) { c0 = default; c1 = default; c2 = default; c3 = new float4(translation, 1); }
        public float4x4(float3x3 rotation, float3 translation) { c0 = new float4(rotation.c0, 0); c1 = new float4(rotation.c1, 0); c2 = new float4(rotation.c2, 0); c3 = new float4(translation, 1); }
        public static implicit operator UnityEngine.Matrix4x4(float4x4 m) => new UnityEngine.Matrix4x4(m.c0, m.c1, m.c2, m.c3);
        public static implicit operator float4x4(UnityEngine.Matrix4x4 m) => new float4x4(m.GetColumn(0), m.GetColumn(1), m.GetColumn(2), m.GetColumn(3));
        public static float4x4 TRS(float3 translation, quaternion rotation, float3 scale) => default;
        public static float4x4 Translate(float3 vector) => default;
        public static float4x4 Scale(float s) => default;
        public static float4x4 Scale(float x, float y, float z) => default;
        public static float4x4 Scale(float3 scales) => default;
        public static float4x4 PerspectiveFov(float verticalFov, float aspect, float near, float far) => default;
        public static float4x4 Ortho(float width, float height, float near, float far) => default;
        public static float4x4 LookAt(float3 eye, float3 target, float3 up) => default;
        public static float4x4 operator +(float4x4 a, float4x4 b) => new float4x4(a.c0 + b.c0, a.c1 + b.c1, a.c2 + b.c2, a.c3 + b.c3);
        public static float4x4 operator +(float4x4 a, float b) => new float4x4(a.c0 + b, a.c1 + b, a.c2 + b, a.c3 + b);
        public static float4x4 operator +(float a, float4x4 b) => new float4x4(a + b.c0, a + b.c1, a + b.c2, a + b.c3);
        public static float4x4 operator -(float4x4 a, float4x4 b) => new float4x4(a.c0 - b.c0, a.c1 - b.c1, a.c2 - b.c2, a.c3 - b.c3);
        public static float4x4 operator -(float4x4 a, float b) => new float4x4(a.c0 - b, a.c1 - b, a.c2 - b, a.c3 - b);
        public static float4x4 operator -(float a, float4x4 b) => new float4x4(a - b.c0, a - b.c1, a - b.c2, a - b.c3);
        public static float4x4 operator *(float4x4 a, float4x4 b) => new float4x4(a.c0 * b.c0, a.c1 * b.c1, a.c2 * b.c2, a.c3 * b.c3);
        public static float4x4 operator *(float4x4 a, float b) => new float4x4(a.c0 * b, a.c1 * b, a.c2 * b, a.c3 * b);
        public static float4x4 operator *(float a, float4x4 b) => new float4x4(a * b.c0, a * b.c1, a * b.c2, a * b.c3);
        public static float4x4 operator /(float4x4 a, float4x4 b) => new float4x4(a.c0 / b.c0, a.c1 / b.c1, a.c2 / b.c2, a.c3 / b.c3);
        public static float4x4 operator /(float4x4 a, float b) => new float4x4(a.c0 / b, a.c1 / b, a.c2 / b, a.c3 / b);
        public static float4x4 operator /(float a, float4x4 b) => new float4x4(a / b.c0, a / b.c1, a / b.c2, a / b.c3);
        public static float4x4 operator -(float4x4 a) => new float4x4(-a.c0, -a.c1, -a.c2, -a.c3);
        public float4 this[int index] { get => index == 0 ? c0 : index == 1 ? c1 : index == 2 ? c2 : index == 3 ? c3 : c3; set { if (index == 0) c0 = value; if (index == 1) c1 = value; if (index == 2) c2 = value; if (index == 3) c3 = value; } }
    }

    public struct double2x2
    {
        public double2 c0; public double2 c1;
        public static readonly double2x2 identity = new double2x2(new double2(1, 0), new double2(0, 1));
        public static readonly double2x2 zero;
        public double2x2(double2 c0, double2 c1) { this.c0 = c0; this.c1 = c1; }
        public double2x2(double m00, double m01, double m10, double m11) { c0 = new double2(m00, m10); c1 = new double2(m01, m11); }
        public double2x2(double v) { c0 = v; c1 = v; }
        public static implicit operator double2x2(float2x2 m) => new double2x2(m.c0, m.c1);
        public static double2x2 operator +(double2x2 a, double2x2 b) => new double2x2(a.c0 + b.c0, a.c1 + b.c1);
        public static double2x2 operator +(double2x2 a, double b) => new double2x2(a.c0 + b, a.c1 + b);
        public static double2x2 operator +(double a, double2x2 b) => new double2x2(a + b.c0, a + b.c1);
        public static double2x2 operator -(double2x2 a, double2x2 b) => new double2x2(a.c0 - b.c0, a.c1 - b.c1);
        public static double2x2 operator -(double2x2 a, double b) => new double2x2(a.c0 - b, a.c1 - b);
        public static double2x2 operator -(double a, double2x2 b) => new double2x2(a - b.c0, a - b.c1);
        public static double2x2 operator *(double2x2 a, double2x2 b) => new double2x2(a.c0 * b.c0, a.c1 * b.c1);
        public static double2x2 operator *(double2x2 a, double b) => new double2x2(a.c0 * b, a.c1 * b);
        public static double2x2 operator *(double a, double2x2 b) => new double2x2(a * b.c0, a * b.c1);
        public static double2x2 operator /(double2x2 a, double2x2 b) => new double2x2(a.c0 / b.c0, a.c1 / b.c1);
        public static double2x2 operator /(double2x2 a, double b) => new double2x2(a.c0 / b, a.c1 / b);
        public static double2x2 operator /(double a, double2x2 b) => new double2x2(a / b.c0, a / b.c1);
        public static double2x2 operator -(double2x2 a) => new double2x2(-a.c0, -a.c1);
        public double2 this[int index] { get => index == 0 ? c0 : index == 1 ? c1 : c1; set { if (index == 0) c0 = value; if (index == 1) c1 = value; } }
    }

    public struct double3x3
    {
        public double3 c0; public double3 c1; public double3 c2;
        public static readonly double3x3 identity = new double3x3(new double3(1, 0, 0), new double3(0, 1, 0), new double3(0, 0, 1));
        public static readonly double3x3 zero;
        public double3x3(double3 c0, double3 c1, double3 c2) { this.c0 = c0; this.c1 = c1; this.c2 = c2; }
        public double3x3(double m00, double m01, double m02, double m10, double m11, double m12, double m20, double m21, double m22) { c0 = new double3(m00, m10, m20); c1 = new double3(m01, m11, m21); c2 = new double3(m02, m12, m22); }
        public double3x3(double v) { c0 = v; c1 = v; c2 = v; }
        public static implicit operator double3x3(float3x3 m) => new double3x3(m.c0, m.c1, m.c2);
        public static double3x3 operator +(double3x3 a, double3x3 b) => new double3x3(a.c0 + b.c0, a.c1 + b.c1, a.c2 + b.c2);
        public static double3x3 operator +(double3x3 a, double b) => new double3x3(a.c0 + b, a.c1 + b, a.c2 + b);
        public static double3x3 operator +(double a, double3x3 b) => new double3x3(a + b.c0, a + b.c1, a + b.c2);
        public static double3x3 operator -(double3x3 a, double3x3 b) => new double3x3(a.c0 - b.c0, a.c1 - b.c1, a.c2 - b.c2);
        public static double3x3 operator -(double3x3 a, double b) => new double3x3(a.c0 - b, a.c1 - b, a.c2 - b);
        public static double3x3 operator -(double a, double3x3 b) => new double3x3(a - b.c0, a - b.c1, a - b.c2);
        public static double3x3 operator *(double3x3 a, double3x3 b) => new double3x3(a.c0 * b.c0, a.c1 * b.c1, a.c2 * b.c2);
        public static double3x3 operator *(double3x3 a, double b) => new double3x3(a.c0 * b, a.c1 * b, a.c2 * b);
        public static double3x3 operator *(double a, double3x3 b) => new double3x3(a * b.c0, a * b.c1, a * b.c2);
        public static double3x3 operator /(double3x3 a, double3x3 b) => new double3x3(a.c0 / b.c0, a.c1 / b.c1, a.c2 / b.c2);
        public static double3x3 operator /(double3x3 a, double b) => new double3x3(a.c0 / b, a.c1 / b, a.c2 / b);
        public static double3x3 operator /(double a, double3x3 b) => new double3x3(a / b.c0, a / b.c1, a / b.c2);
        public static double3x3 operator -(double3x3 a) => new double3x3(-a.c0, -a.c1, -a.c2);
        public double3 this[int index] { get => index == 0 ? c0 : index == 1 ? c1 : index == 2 ? c2 : c2; set { if (index == 0) c0 = value; if (index == 1) c1 = value; if (index == 2) c2 = value; } }
    }

    public struct double4x4
    {
        public double4 c0; public double4 c1; public double4 c2; public double4 c3;
        public static readonly double4x4 identity = new double4x4(new double4(1, 0, 0, 0), new double4(0, 1, 0, 0), new double4(0, 0, 1, 0), new double4(0, 0, 0, 1));
        public static readonly double4x4 zero;
        public double4x4(double4 c0, double4 c1, double4 c2, double4 c3) { this.c0 = c0; this.c1 = c1; this.c2 = c2; this.c3 = c3; }
        public double4x4(double m00, double m01, double m02, double m03, double m10, double m11, double m12, double m13, double m20, double m21, double m22, double m23, double m30, double m31, double m32, double m33) { c0 = new double4(m00, m10, m20, m30); c1 = new double4(m01, m11, m21, m31); c2 = new double4(m02, m12, m22, m32); c3 = new double4(m03, m13, m23, m33); }
        public double4x4(double v) { c0 = v; c1 = v; c2 = v; c3 = v; }
        public static implicit operator double4x4(float4x4 m) => new double4x4(m.c0, m.c1, m.c2, m.c3);
        public static double4x4 operator +(double4x4 a, double4x4 b) => new double4x4(a.c0 + b.c0, a.c1 + b.c1, a.c2 + b.c2, a.c3 + b.c3);
        public static double4x4 operator +(double4x4 a, double b) => new double4x4(a.c0 + b, a.c1 + b, a.c2 + b, a.c3 + b);
        public static double4x4 operator +(double a, double4x4 b) => new double4x4(a + b.c0, a + b.c1, a + b.c2, a + b.c3);
        public static double4x4 operator -(double4x4 a, double4x4 b) => new double4x4(a.c0 - b.c0, a.c1 - b.c1, a.c2 - b.c2, a.c3 - b.c3);
        public static double4x4 operator -(double4x4 a, double b) => new double4x4(a.c0 - b, a.c1 - b, a.c2 - b, a.c3 - b);
        public static double4x4 operator -(double a, double4x4 b) => new double4x4(a - b.c0, a - b.c1, a - b.c2, a - b.c3);
        public static double4x4 operator *(double4x4 a, double4x4 b) => new double4x4(a.c0 * b.c0, a.c1 * b.c1, a.c2 * b.c2, a.c3 * b.c3);
        public static double4x4 operator *(double4x4 a, double b) => new double4x4(a.c0 * b, a.c1 * b, a.c2 * b, a.c3 * b);
        public static double4x4 operator *(double a, double4x4 b) => new double4x4(a * b.c0, a * b.c1, a * b.c2, a * b.c3);
        public static double4x4 operator /(double4x4 a, double4x4 b) => new double4x4(a.c0 / b.c0, a.c1 / b.c1, a.c2 / b.c2, a.c3 / b.c3);
        public static double4x4 operator /(double4x4 a, double b) => new double4x4(a.c0 / b, a.c1 / b, a.c2 / b, a.c3 / b);
        public static double4x4 operator /(double a, double4x4 b) => new double4x4(a / b.c0, a / b.c1, a / b.c2, a / b.c3);
        public static double4x4 operator -(double4x4 a) => new double4x4(-a.c0, -a.c1, -a.c2, -a.c3);
        public double4 this[int index] { get => index == 0 ? c0 : index == 1 ? c1 : index == 2 ? c2 : index == 3 ? c3 : c3; set { if (index == 0) c0 = value; if (index == 1) c1 = value; if (index == 2) c2 = value; if (index == 3) c3 = value; } }
    }

    public struct quaternion : System.IEquatable<quaternion>
    {
        public float4 value;
        public static readonly quaternion identity = new quaternion(0, 0, 0, 1);
        public quaternion(float x, float y, float z, float w) { value = new float4(x, y, z, w); }
        public quaternion(float4 value) { this.value = value; }
        public quaternion(float3x3 m) { value = default; }
        public quaternion(float4x4 m) { value = default; }
        public static implicit operator quaternion(float4 v) => new quaternion(v);
        public static implicit operator UnityEngine.Quaternion(quaternion q) => new UnityEngine.Quaternion(q.value.x, q.value.y, q.value.z, q.value.w);
        public static implicit operator quaternion(UnityEngine.Quaternion q) => new quaternion(q.x, q.y, q.z, q.w);
        public static quaternion AxisAngle(float3 axis, float angle) => default;
        public static quaternion Euler(float3 xyz, RotationOrder order = RotationOrder.ZXY) => default;
        public static quaternion Euler(float x, float y, float z, RotationOrder order = RotationOrder.Default) => default;
        public static quaternion EulerXYZ(float3 xyz) => default;
        public static quaternion EulerZXY(float3 xyz) => default;
        public static quaternion LookRotation(float3 forward, float3 up) => default;
        public static quaternion LookRotationSafe(float3 forward, float3 up) => default;
        public static quaternion RotateX(float angle) => default;
        public static quaternion RotateY(float angle) => default;
        public static quaternion RotateZ(float angle) => default;
        public bool Equals(quaternion other) => value.Equals(other.value);
        public override bool Equals(object other) => other is quaternion q && Equals(q);
        public override int GetHashCode() => value.GetHashCode();
    }

    public static partial class math
    {
        public const float PI = 3.14159265358979323846f;
        public const float TAU = 6.28318530717958647692f;
        public const float E = 2.71828182845904523536f;
        public const float EPSILON = 1.1920928955078125e-7f;
        public const float INFINITY = float.PositiveInfinity;
        public const double PI_DBL = 3.14159265358979323846;
        public static float abs(float x) => default;
        public static float min(float x, float y) => default;
        public static float max(float x, float y) => default;
        public static float clamp(float valueToClamp, float lowerBound, float upperBound) => default;
        public static float sign(float x) => default;
        public static float2 abs(float2 x) => default;
        public static float2 min(float2 x, float2 y) => default;
        public static float2 max(float2 x, float2 y) => default;
        public static float2 clamp(float2 valueToClamp, float2 lowerBound, float2 upperBound) => default;
        public static float2 sign(float2 x) => default;
        public static float3 abs(float3 x) => default;
        public static float3 min(float3 x, float3 y) => default;
        public static float3 max(float3 x, float3 y) => default;
        public static float3 clamp(float3 valueToClamp, float3 lowerBound, float3 upperBound) => default;
        public static float3 sign(float3 x) => default;
        public static float4 abs(float4 x) => default;
        public static float4 min(float4 x, float4 y) => default;
        public static float4 max(float4 x, float4 y) => default;
        public static float4 clamp(float4 valueToClamp, float4 lowerBound, float4 upperBound) => default;
        public static float4 sign(float4 x) => default;
        public static double abs(double x) => default;
        public static double min(double x, double y) => default;
        public static double max(double x, double y) => default;
        public static double clamp(double valueToClamp, double lowerBound, double upperBound) => default;
        public static double sign(double x) => default;
        public static double2 abs(double2 x) => default;
        public static double2 min(double2 x, double2 y) => default;
        public static double2 max(double2 x, double2 y) => default;
        public static double2 clamp(double2 valueToClamp, double2 lowerBound, double2 upperBound) => default;
        public static double2 sign(double2 x) => default;
        public static double3 abs(double3 x) => default;
        public static double3 min(double3 x, double3 y) => default;
        public static double3 max(double3 x, double3 y) => default;
        public static double3 clamp(double3 valueToClamp, double3 lowerBound, double3 upperBound) => default;
        public static double3 sign(double3 x) => default;
        public static double4 abs(double4 x) => default;
        public static double4 min(double4 x, double4 y) => default;
        public static double4 max(double4 x, double4 y) => default;
        public static double4 clamp(double4 valueToClamp, double4 lowerBound, double4 upperBound) => default;
        public static double4 sign(double4 x) => default;
        public static int abs(int x) => default;
        public static int min(int x, int y) => default;
        public static int max(int x, int y) => default;
        public static int clamp(int valueToClamp, int lowerBound, int upperBound) => default;
        public static int sign(int x) => default;
        public static int2 abs(int2 x) => default;
        public static int2 min(int2 x, int2 y) => default;
        public static int2 max(int2 x, int2 y) => default;
        public static int2 clamp(int2 valueToClamp, int2 lowerBound, int2 upperBound) => default;
        public static int2 sign(int2 x) => default;
        public static int3 abs(int3 x) => default;
        public static int3 min(int3 x, int3 y) => default;
        public static int3 max(int3 x, int3 y) => default;
        public static int3 clamp(int3 valueToClamp, int3 lowerBound, int3 upperBound) => default;
        public static int3 sign(int3 x) => default;
        public static int4 abs(int4 x) => default;
        public static int4 min(int4 x, int4 y) => default;
        public static int4 max(int4 x, int4 y) => default;
        public static int4 clamp(int4 valueToClamp, int4 lowerBound, int4 upperBound) => default;
        public static int4 sign(int4 x) => default;
        public static float floor(float x) => default;
        public static float ceil(float x) => default;
        public static float round(float x) => default;
        public static float trunc(float x) => default;
        public static float frac(float x) => default;
        public static float sqrt(float x) => default;
        public static float rsqrt(float x) => default;
        public static float saturate(float x) => default;
        public static float radians(float x) => default;
        public static float degrees(float x) => default;
        public static float sin(float x) => default;
        public static float cos(float x) => default;
        public static float tan(float x) => default;
        public static float asin(float x) => default;
        public static float acos(float x) => default;
        public static float atan(float x) => default;
        public static float exp(float x) => default;
        public static float exp2(float x) => default;
        public static float log(float x) => default;
        public static float log2(float x) => default;
        public static float log10(float x) => default;
        public static float rcp(float x) => default;
        public static float atan2(float y, float x) => default;
        public static float pow(float x, float y) => default;
        public static float step(float threshold, float x) => default;
        public static float lerp(float start, float end, float t) => default;
        public static float unlerp(float start, float end, float x) => default;
        public static float smoothstep(float xMin, float xMax, float x) => default;
        public static float select(float falseValue, float trueValue, bool test) => default;
        public static bool isnan(float x) => default;
        public static float2 floor(float2 x) => default;
        public static float2 ceil(float2 x) => default;
        public static float2 round(float2 x) => default;
        public static float2 trunc(float2 x) => default;
        public static float2 frac(float2 x) => default;
        public static float2 sqrt(float2 x) => default;
        public static float2 rsqrt(float2 x) => default;
        public static float2 saturate(float2 x) => default;
        public static float2 radians(float2 x) => default;
        public static float2 degrees(float2 x) => default;
        public static float2 sin(float2 x) => default;
        public static float2 cos(float2 x) => default;
        public static float2 tan(float2 x) => default;
        public static float2 asin(float2 x) => default;
        public static float2 acos(float2 x) => default;
        public static float2 atan(float2 x) => default;
        public static float2 exp(float2 x) => default;
        public static float2 exp2(float2 x) => default;
        public static float2 log(float2 x) => default;
        public static float2 log2(float2 x) => default;
        public static float2 log10(float2 x) => default;
        public static float2 rcp(float2 x) => default;
        public static float2 atan2(float2 y, float2 x) => default;
        public static float2 pow(float2 x, float2 y) => default;
        public static float2 step(float2 threshold, float2 x) => default;
        public static float2 lerp(float2 start, float2 end, float2 t) => default;
        public static float2 lerp(float2 start, float2 end, float t) => default;
        public static float2 unlerp(float2 start, float2 end, float2 x) => default;
        public static float2 smoothstep(float2 xMin, float2 xMax, float2 x) => default;
        public static float2 select(float2 falseValue, float2 trueValue, bool test) => default;
        public static float dot(float2 x, float2 y) => default;
        public static float length(float2 x) => default;
        public static float lengthsq(float2 x) => default;
        public static float distance(float2 x, float2 y) => default;
        public static float distancesq(float2 x, float2 y) => default;
        public static float2 normalize(float2 x) => default;
        public static float2 normalizesafe(float2 x, float2 defaultvalue = default) => default;
        public static float2 reflect(float2 i, float2 n) => default;
        public static float csum(float2 x) => default;
        public static float cmin(float2 x) => default;
        public static float cmax(float2 x) => default;
        public static bool2 isnan(float2 x) => default;
        public static float3 floor(float3 x) => default;
        public static float3 ceil(float3 x) => default;
        public static float3 round(float3 x) => default;
        public static float3 trunc(float3 x) => default;
        public static float3 frac(float3 x) => default;
        public static float3 sqrt(float3 x) => default;
        public static float3 rsqrt(float3 x) => default;
        public static float3 saturate(float3 x) => default;
        public static float3 radians(float3 x) => default;
        public static float3 degrees(float3 x) => default;
        public static float3 sin(float3 x) => default;
        public static float3 cos(float3 x) => default;
        public static float3 tan(float3 x) => default;
        public static float3 asin(float3 x) => default;
        public static float3 acos(float3 x) => default;
        public static float3 atan(float3 x) => default;
        public static float3 exp(float3 x) => default;
        public static float3 exp2(float3 x) => default;
        public static float3 log(float3 x) => default;
        public static float3 log2(float3 x) => default;
        public static float3 log10(float3 x) => default;
        public static float3 rcp(float3 x) => default;
        public static float3 atan2(float3 y, float3 x) => default;
        public static float3 pow(float3 x, float3 y) => default;
        public static float3 step(float3 threshold, float3 x) => default;
        public static float3 lerp(float3 start, float3 end, float3 t) => default;
        public static float3 lerp(float3 start, float3 end, float t) => default;
        public static float3 unlerp(float3 start, float3 end, float3 x) => default;
        public static float3 smoothstep(float3 xMin, float3 xMax, float3 x) => default;
        public static float3 select(float3 falseValue, float3 trueValue, bool test) => default;
        public static float dot(float3 x, float3 y) => default;
        public static float length(float3 x) => default;
        public static float lengthsq(float3 x) => default;
        public static float distance(float3 x, float3 y) => default;
        public static float distancesq(float3 x, float3 y) => default;
        public static float3 normalize(float3 x) => default;
        public static float3 normalizesafe(float3 x, float3 defaultvalue = default) => default;
        public static float3 reflect(float3 i, float3 n) => default;
        public static float csum(float3 x) => default;
        public static float cmin(float3 x) => default;
        public static float cmax(float3 x) => default;
        public static bool3 isnan(float3 x) => default;
        public static float4 floor(float4 x) => default;
        public static float4 ceil(float4 x) => default;
        public static float4 round(float4 x) => default;
        public static float4 trunc(float4 x) => default;
        public static float4 frac(float4 x) => default;
        public static float4 sqrt(float4 x) => default;
        public static float4 rsqrt(float4 x) => default;
        public static float4 saturate(float4 x) => default;
        public static float4 radians(float4 x) => default;
        public static float4 degrees(float4 x) => default;
        public static float4 sin(float4 x) => default;
        public static float4 cos(float4 x) => default;
        public static float4 tan(float4 x) => default;
        public static float4 asin(float4 x) => default;
        public static float4 acos(float4 x) => default;
        public static float4 atan(float4 x) => default;
        public static float4 exp(float4 x) => default;
        public static float4 exp2(float4 x) => default;
        public static float4 log(float4 x) => default;
        public static float4 log2(float4 x) => default;
        public static float4 log10(float4 x) => default;
        public static float4 rcp(float4 x) => default;
        public static float4 atan2(float4 y, float4 x) => default;
        public static float4 pow(float4 x, float4 y) => default;
        public static float4 step(float4 threshold, float4 x) => default;
        public static float4 lerp(float4 start, float4 end, float4 t) => default;
        public static float4 lerp(float4 start, float4 end, float t) => default;
        public static float4 unlerp(float4 start, float4 end, float4 x) => default;
        public static float4 smoothstep(float4 xMin, float4 xMax, float4 x) => default;
        public static float4 select(float4 falseValue, float4 trueValue, bool test) => default;
        public static float dot(float4 x, float4 y) => default;
        public static float length(float4 x) => default;
        public static float lengthsq(float4 x) => default;
        public static float distance(float4 x, float4 y) => default;
        public static float distancesq(float4 x, float4 y) => default;
        public static float4 normalize(float4 x) => default;
        public static float4 normalizesafe(float4 x, float4 defaultvalue = default) => default;
        public static float4 reflect(float4 i, float4 n) => default;
        public static float csum(float4 x) => default;
        public static float cmin(float4 x) => default;
        public static float cmax(float4 x) => default;
        public static bool4 isnan(float4 x) => default;
        public static double floor(double x) => default;
        public static double ceil(double x) => default;
        public static double round(double x) => default;
        public static double trunc(double x) => default;
        public static double frac(double x) => default;
        public static double sqrt(double x) => default;
        public static double rsqrt(double x) => default;
        public static double saturate(double x) => default;
        public static double radians(double x) => default;
        public static double degrees(double x) => default;
        public static double sin(double x) => default;
        public static double cos(double x) => default;
        public static double tan(double x) => default;
        public static double asin(double x) => default;
        public static double acos(double x) => default;
        public static double atan(double x) => default;
        public static double exp(double x) => default;
        public static double exp2(double x) => default;
        public static double log(double x) => default;
        public static double log2(double x) => default;
        public static double log10(double x) => default;
        public static double rcp(double x) => default;
        public static double atan2(double y, double x) => default;
        public static double pow(double x, double y) => default;
        public static double step(double threshold, double x) => default;
        public static double lerp(double start, double end, double t) => default;
        public static double unlerp(double start, double end, double x) => default;
        public static double smoothstep(double xMin, double xMax, double x) => default;
        public static double select(double falseValue, double trueValue, bool test) => default;
        public static bool isnan(double x) => default;
        public static double2 floor(double2 x) => default;
        public static double2 ceil(double2 x) => default;
        public static double2 round(double2 x) => default;
        public static double2 trunc(double2 x) => default;
        public static double2 frac(double2 x) => default;
        public static double2 sqrt(double2 x) => default;
        public static double2 rsqrt(double2 x) => default;
        public static double2 saturate(double2 x) => default;
        public static double2 radians(double2 x) => default;
        public static double2 degrees(double2 x) => default;
        public static double2 sin(double2 x) => default;
        public static double2 cos(double2 x) => default;
        public static double2 tan(double2 x) => default;
        public static double2 asin(double2 x) => default;
        public static double2 acos(double2 x) => default;
        public static double2 atan(double2 x) => default;
        public static double2 exp(double2 x) => default;
        public static double2 exp2(double2 x) => default;
        public static double2 log(double2 x) => default;
        public static double2 log2(double2 x) => default;
        public static double2 log10(double2 x) => default;
        public static double2 rcp(double2 x) => default;
        public static double2 atan2(double2 y, double2 x) => default;
        public static double2 pow(double2 x, double2 y) => default;
        public static double2 step(double2 threshold, double2 x) => default;
        public static double2 lerp(double2 start, double2 end, double2 t) => default;
        public static double2 lerp(double2 start, double2 end, double t) => default;
        public static double2 unlerp(double2 start, double2 end, double2 x) => default;
        public static double2 smoothstep(double2 xMin, double2 xMax, double2 x) => default;
        public static double2 select(double2 falseValue, double2 trueValue, bool test) => default;
        public static double dot(double2 x, double2 y) => default;
        public static double length(double2 x) => default;
        public static double lengthsq(double2 x) => default;
        public static double distance(double2 x, double2 y) => default;
        public static double distancesq(double2 x, double2 y) => default;
        public static double2 normalize(double2 x) => default;
        public static double2 normalizesafe(double2 x, double2 defaultvalue = default) => default;
        public static double2 reflect(double2 i, double2 n) => default;
        public static double csum(double2 x) => default;
        public static double cmin(double2 x) => default;
        public static double cmax(double2 x) => default;
        public static bool2 isnan(double2 x) => default;
        public static double3 floor(double3 x) => default;
        public static double3 ceil(double3 x) => default;
        public static double3 round(double3 x) => default;
        public static double3 trunc(double3 x) => default;
        public static double3 frac(double3 x) => default;
        public static double3 sqrt(double3 x) => default;
        public static double3 rsqrt(double3 x) => default;
        public static double3 saturate(double3 x) => default;
        public static double3 radians(double3 x) => default;
        public static double3 degrees(double3 x) => default;
        public static double3 sin(double3 x) => default;
        public static double3 cos(double3 x) => default;
        public static double3 tan(double3 x) => default;
        public static double3 asin(double3 x) => default;
        public static double3 acos(double3 x) => default;
        public static double3 atan(double3 x) => default;
        public static double3 exp(double3 x) => default;
        public static double3 exp2(double3 x) => default;
        public static double3 log(double3 x) => default;
        public static double3 log2(double3 x) => default;
        public static double3 log10(double3 x) => default;
        public static double3 rcp(double3 x) => default;
        public static double3 atan2(double3 y, double3 x) => default;
        public static double3 pow(double3 x, double3 y) => default;
        public static double3 step(double3 threshold, double3 x) => default;
        public static double3 lerp(double3 start, double3 end, double3 t) => default;
        public static double3 lerp(double3 start, double3 end, double t) => default;
        public static double3 unlerp(double3 start, double3 end, double3 x) => default;
        public static double3 smoothstep(double3 xMin, double3 xMax, double3 x) => default;
        public static double3 select(double3 falseValue, double3 trueValue, bool test) => default;
        public static double dot(double3 x, double3 y) => default;
        public static double length(double3 x) => default;
        public static double lengthsq(double3 x) => default;
        public static double distance(double3 x, double3 y) => default;
        public static double distancesq(double3 x, double3 y) => default;
        public static double3 normalize(double3 x) => default;
        public static double3 normalizesafe(double3 x, double3 defaultvalue = default) => default;
        public static double3 reflect(double3 i, double3 n) => default;
        public static double csum(double3 x) => default;
        public static double cmin(double3 x) => default;
        public static double cmax(double3 x) => default;
        public static bool3 isnan(double3 x) => default;
        public static double4 floor(double4 x) => default;
        public static double4 ceil(double4 x) => default;
        public static double4 round(double4 x) => default;
        public static double4 trunc(double4 x) => default;
        public static double4 frac(double4 x) => default;
        public static double4 sqrt(double4 x) => default;
        public static double4 rsqrt(double4 x) => default;
        public static double4 saturate(double4 x) => default;
        public static double4 radians(double4 x) => default;
        public static double4 degrees(double4 x) => default;
        public static double4 sin(double4 x) => default;
        public static double4 cos(double4 x) => default;
        public static double4 tan(double4 x) => default;
        public static double4 asin(double4 x) => default;
        public static double4 acos(double4 x) => default;
        public static double4 atan(double4 x) => default;
        public static double4 exp(double4 x) => default;
        public static double4 exp2(double4 x) => default;
        public static double4 log(double4 x) => default;
        public static double4 log2(double4 x) => default;
        public static double4 log10(double4 x) => default;
        public static double4 rcp(double4 x) => default;
        public static double4 atan2(double4 y, double4 x) => default;
        public static double4 pow(double4 x, double4 y) => default;
        public static double4 step(double4 threshold, double4 x) => default;
        public static double4 lerp(double4 start, double4 end, double4 t) => default;
        public static double4 lerp(double4 start, double4 end, double t) => default;
        public static double4 unlerp(double4 start, double4 end, double4 x) => default;
        public static double4 smoothstep(double4 xMin, double4 xMax, double4 x) => default;
        public static double4 select(double4 falseValue, double4 trueValue, bool test) => default;
        public static double dot(double4 x, double4 y) => default;
        public static double length(double4 x) => default;
        public static double lengthsq(double4 x) => default;
        public static double distance(double4 x, double4 y) => default;
        public static double distancesq(double4 x, double4 y) => default;
        public static double4 normalize(double4 x) => default;
        public static double4 normalizesafe(double4 x, double4 defaultvalue = default) => default;
        public static double4 reflect(double4 i, double4 n) => default;
        public static double csum(double4 x) => default;
        public static double cmin(double4 x) => default;
        public static double cmax(double4 x) => default;
        public static bool4 isnan(double4 x) => default;
        public static float3 cross(float3 x, float3 y) => default;
        public static double3 cross(double3 x, double3 y) => default;
        public static bool any(bool2 x) => default;
        public static bool all(bool2 x) => default;
        public static bool any(bool3 x) => default;
        public static bool all(bool3 x) => default;
        public static bool any(bool4 x) => default;
        public static bool all(bool4 x) => default;
        public static float2x2 mul(float2x2 a, float2x2 b) => default;
        public static float2 mul(float2x2 a, float2 b) => default;
        public static float2 mul(float2 a, float2x2 b) => default;
        public static float2x2 transpose(float2x2 v) => default;
        public static float2x2 inverse(float2x2 m) => default;
        public static float determinant(float2x2 m) => default;
        public static float3x3 mul(float3x3 a, float3x3 b) => default;
        public static float3 mul(float3x3 a, float3 b) => default;
        public static float3 mul(float3 a, float3x3 b) => default;
        public static float3x3 transpose(float3x3 v) => default;
        public static float3x3 inverse(float3x3 m) => default;
        public static float determinant(float3x3 m) => default;
        public static float4x4 mul(float4x4 a, float4x4 b) => default;
        public static float4 mul(float4x4 a, float4 b) => default;
        public static float4 mul(float4 a, float4x4 b) => default;
        public static float4x4 transpose(float4x4 v) => default;
        public static float4x4 inverse(float4x4 m) => default;
        public static float determinant(float4x4 m) => default;
        public static double2x2 mul(double2x2 a, double2x2 b) => default;
        public static double2 mul(double2x2 a, double2 b) => default;
        public static double2 mul(double2 a, double2x2 b) => default;
        public static double2x2 transpose(double2x2 v) => default;
        public static double2x2 inverse(double2x2 m) => default;
        public static double determinant(double2x2 m) => default;
        public static double3x3 mul(double3x3 a, double3x3 b) => default;
        public static double3 mul(double3x3 a, double3 b) => default;
        public static double3 mul(double3 a, double3x3 b) => default;
        public static double3x3 transpose(double3x3 v) => default;
        public static double3x3 inverse(double3x3 m) => default;
        public static double determinant(double3x3 m) => default;
        public static double4x4 mul(double4x4 a, double4x4 b) => default;
        public static double4 mul(double4x4 a, double4 b) => default;
        public static double4 mul(double4 a, double4x4 b) => default;
        public static double4x4 transpose(double4x4 v) => default;
        public static double4x4 inverse(double4x4 m) => default;
        public static double determinant(double4x4 m) => default;
        public static float3 rotate(float4x4 a, float3 b) => default;
        public static float3 transform(float4x4 a, float3 b) => default;
        public static quaternion mul(quaternion a, quaternion b) => default;
        public static float3 mul(quaternion q, float3 v) => default;
        public static float3 rotate(quaternion q, float3 v) => default;
        public static quaternion inverse(quaternion q) => default;
        public static quaternion conjugate(quaternion q) => default;
        public static quaternion normalize(quaternion q) => default;
        public static quaternion normalizesafe(quaternion q) => default;
        public static quaternion slerp(quaternion q1, quaternion q2, float t) => default;
        public static quaternion nlerp(quaternion q1, quaternion q2, float t) => default;
        public static float dot(quaternion a, quaternion b) => default;
        public static float length(quaternion q) => default;
        public static float angle(quaternion q1, quaternion q2) => default;
        public static float3 forward(quaternion q) => default;
        public static float3 up(quaternion q) => default;
        public static float3 right(quaternion q) => default;
        public static quaternion quaternion(float x, float y, float z, float w) => default;
        public static quaternion quaternion(float4 value) => default;
        public static bool2 bool2(bool x, bool y) => default;
        public static bool2 bool2(bool v) => default;
        public static bool3 bool3(bool x, bool y, bool z) => default;
        public static bool3 bool3(bool v) => default;
        public static bool3 bool3(bool2 xy, bool z) => default;
        public static bool4 bool4(bool x, bool y, bool z, bool w) => default;
        public static bool4 bool4(bool v) => default;
        public static bool4 bool4(bool3 xyz, bool w) => default;
        public static bool4 bool4(bool2 xy, bool2 zw) => default;
        public static int2 int2(int x, int y) => default;
        public static int2 int2(int v) => default;
        public static int3 int3(int x, int y, int z) => default;
        public static int3 int3(int v) => default;
        public static int3 int3(int2 xy, int z) => default;
        public static int4 int4(int x, int y, int z, int w) => default;
        public static int4 int4(int v) => default;
        public static int4 int4(int3 xyz, int w) => default;
        public static int4 int4(int2 xy, int2 zw) => default;
        public static float2 float2(float x, float y) => default;
        public static float2 float2(float v) => default;
        public static float3 float3(float x, float y, float z) => default;
        public static float3 float3(float v) => default;
        public static float3 float3(float2 xy, float z) => default;
        public static float4 float4(float x, float y, float z, float w) => default;
        public static float4 float4(float v) => default;
        public static float4 float4(float3 xyz, float w) => default;
        public static float4 float4(float2 xy, float2 zw) => default;
        public static double2 double2(double x, double y) => default;
        public static double2 double2(double v) => default;
        public static double3 double3(double x, double y, double z) => default;
        public static double3 double3(double v) => default;
        public static double3 double3(double2 xy, double z) => default;
        public static double4 double4(double x, double y, double z, double w) => default;
        public static double4 double4(double v) => default;
        public static double4 double4(double3 xyz, double w) => default;
        public static double4 double4(double2 xy, double2 zw) => default;
        public static float2x2 float2x2(float2 c0, float2 c1) => default;
        public static float3x3 float3x3(float3 c0, float3 c1, float3 c2) => default;
        public static float4x4 float4x4(float4 c0, float4 c1, float4 c2, float4 c3) => default;
        public static double2x2 double2x2(double2 c0, double2 c1) => default;
        public static double3x3 double3x3(double3 c0, double3 c1, double3 c2) => default;
        public static double4x4 double4x4(double4 c0, double4 c1, double4 c2, double4 c3) => default;
    }
}
