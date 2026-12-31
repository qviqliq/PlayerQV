$bytes=[IO.File]::ReadAllBytes("$PWD\portal.jpg")
[IO.File]::WriteAllText("$PWD\out\art.h","static const unsigned char art[] = {" + ($bytes -join ',') + "};")
