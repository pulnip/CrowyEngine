namespace Crowy
{
    enum class Shape { Box, Sphere };

    int cornersOf(Shape shape) {
        // expected-error@+1 {{'Sphere' not handled in switch}}
        switch(shape) {
        case Shape::Box:
            return 8;
        }
        return 0;
    }
}
