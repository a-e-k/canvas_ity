// Correctness harness for canvas_ity optimization work.
// Renders a deterministic corpus of scenes and writes the raw RGBA8 output
// of each scene to a single output file, plus a FNV-1a64 checksum per scene
// to stdout.  Compile against different copies of canvas_ity.hpp and compare
// outputs byte for byte to detect any change in rendering behavior.
//
//   clang++ -O2 -Ibench/base -o bench/build/correct_base bench/correctness.cpp
//   ./correct_base out.bin

#define CANVAS_ITY_IMPLEMENTATION
#include "canvas_ity.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace canvas_ity;

// Deterministic pseudo-random number generator (xorshift), so that the
// corpus is identical for every build and run.
static unsigned long long rng_state = 0x9e3779b97f4a7c15ULL;
static float frand()
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return static_cast< float >( rng_state & 0xffffffULL ) /
           static_cast< float >( 0x1000000ULL );
}
static float frange( float low, float high )
{
    return low + frand() * ( high - low );
}

static unsigned long long fnv( unsigned char const *data, size_t bytes )
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for ( size_t index = 0; index < bytes; ++index )
    {
        hash ^= data[ index ];
        hash *= 0x100000001b3ULL;
    }
    return hash;
}

static void emit( FILE *out, canvas &that, int width, int height,
                  char const *name )
{
    std::vector< unsigned char > image( 4 * static_cast< size_t >( width ) *
                                       static_cast< size_t >( height ) );
    that.get_image_data( &image.front(), width, height, 4 * width, 0, 0 );
    fwrite( &image.front(), 1, image.size(), out );
    printf( "%s %016llx\n", name,
            fnv( &image.front(), image.size() ) );
}

// A synthetic image with smooth variation and alpha, for patterns/images.
static void make_image( std::vector< unsigned char > &image, int width,
                        int height )
{
    image.resize( 4 * static_cast< size_t >( width ) * height );
    for ( int y = 0; y < height; ++y )
        for ( int x = 0; x < width; ++x )
        {
            int index = 4 * ( y * width + x );
            image[ index + 0 ] = static_cast< unsigned char >( x * 255 /
                ( width > 1 ? width - 1 : 1 ) );
            image[ index + 1 ] = static_cast< unsigned char >( y * 255 /
                ( height > 1 ? height - 1 : 1 ) );
            image[ index + 2 ] = static_cast< unsigned char >(
                ( ( x + y ) * 127 ) /
                ( width + height > 1 ? width + height - 2 : 1 ) );
            image[ index + 3 ] = static_cast< unsigned char >(
                64 + ( ( x * x + y * y ) % 192 ) );
        }
}

int main( int argc, char **argv )
{
    if ( argc < 2 )
    {
        printf( "usage: %s <outfile>\n", argv[ 0 ] );
        return 1;
    }
    FILE *out = fopen( argv[ 1 ], "wb" );
    if ( !out )
        return 1;

    std::vector< unsigned char > source;
    make_image( source, 24, 16 );
    std::vector< unsigned char > source_big;
    make_image( source_big, 200, 150 );

    // Many scenes of varying sizes and workloads.
    struct size_data { int width; int height; };
    size_data const sizes[] = { { 64, 64 }, { 257, 251 }, { 512, 512 } };

    for ( int variant = 0; variant < 3; ++variant )
    {
        int width = sizes[ variant ].width;
        int height = sizes[ variant ].height;
        float w = static_cast< float >( width );
        float h = static_cast< float >( height );
        rng_state = 0x9e3779b97f4a7c15ULL + variant;

        // Scene: random filled and stroked cubic paths.
        {
            canvas that( width, height );
            that.set_color( fill_style, 0.9f, 0.5f, 0.2f, 1.0f );
            for ( int subpath = 0; subpath < 40; ++subpath )
            {
                that.begin_path();
                float x = frange( -0.2f * w, 1.2f * w );
                float y = frange( -0.2f * h, 1.2f * h );
                that.move_to( x, y );
                int segments = 2 + static_cast< int >( frand() * 6.0f );
                for ( int step = 0; step < segments; ++step )
                    that.bezier_curve_to(
                        frange( -0.3f * w, 1.3f * w ),
                        frange( -0.3f * h, 1.3f * h ),
                        frange( -0.3f * w, 1.3f * w ),
                        frange( -0.3f * h, 1.3f * h ),
                        frange( -0.3f * w, 1.3f * w ),
                        frange( -0.3f * h, 1.3f * h ) );
                if ( frand() < 0.5f )
                    that.close_path();
                if ( frand() < 0.5f )
                    that.fill();
                else
                {
                    that.set_line_width( frange( 0.3f, 6.0f ) );
                    that.set_color( stroke_style, frand(), frand(), frand(),
                                    frand() );
                    that.line_cap = frand() < 0.3f ? circle :
                                    frand() < 0.5f ? square : butt;
                    that.line_join = frand() < 0.3f ? rounded :
                                     frand() < 0.5f ? bevel : miter;
                    that.stroke();
                }
            }
            emit( out, that, width, height, "random_paths" );
        }

        // Scene: gradients with several stops and transforms.
        {
            canvas that( width, height );
            that.set_linear_gradient( fill_style, 0.1f * w, 0.2f * h,
                                      0.9f * w, 0.8f * h );
            that.add_color_stop( fill_style, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f );
            that.add_color_stop( fill_style, 0.3f, 0.0f, 1.0f, 0.0f, 0.6f );
            that.add_color_stop( fill_style, 0.6f, 0.0f, 0.0f, 1.0f, 0.2f );
            that.add_color_stop( fill_style, 1.0f, 1.0f, 1.0f, 0.0f, 0.9f );
            that.fill_rectangle( 0.0f, 0.0f, w, h );
            that.translate( 0.5f * w, 0.5f * h );
            that.rotate( 0.7f );
            that.scale( 1.3f, 0.8f );
            that.translate( -0.5f * w, -0.5f * h );
            that.set_radial_gradient( fill_style, 0.45f * w, 0.5f * h,
                                      0.05f * w, 0.55f * w, 0.5f * h,
                                      0.35f * w );
            that.add_color_stop( fill_style, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f );
            that.add_color_stop( fill_style, 0.5f, 1.0f, 0.0f, 1.0f, 0.5f );
            that.add_color_stop( fill_style, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f );
            that.begin_path();
            that.arc( 0.5f * w, 0.5f * h, 0.3f * w, 0.0f, 6.2831f, false );
            that.fill();
            emit( out, that, width, height, "gradients" );
        }

        // Scene: patterns and images at various scales.
        {
            canvas that( width, height );
            that.set_pattern( fill_style, &source.front(), 24, 16, 24 * 4,
                              repeat );
            that.fill_rectangle( 0.0f, 0.0f, w, h );
            that.save();
            that.translate( 0.1f * w, 0.1f * h );
            that.rotate( 0.5f );
            that.scale( 3.0f, 2.0f );
            that.set_pattern( fill_style, &source.front(), 24, 16, 24 * 4,
                              no_repeat );
            that.fill_rectangle( 0.0f, 0.0f, 0.3f * w, 0.3f * h );
            that.restore();
            that.set_pattern( fill_style, &source.front(), 24, 16, 24 * 4,
                              repeat_x );
            that.translate( 0.0f, 0.6f * h );
            that.fill_rectangle( 0.0f, 0.0f, w, 0.2f * h );
            that.draw_image( &source_big.front(), 200, 150, 200 * 4,
                             0.55f * w, 0.05f * h, 0.4f * w, 0.35f * h );
            that.draw_image( &source.front(), 24, 16, 24 * 4,
                             0.05f * w, 0.05f * h, 0.25f * w, 0.25f * h );
            emit( out, that, width, height, "patterns" );
        }

        // Scene: shadows of many kinds.
        {
            canvas that( width, height );
            that.set_shadow_color( 0.0f, 0.0f, 0.0f, 0.7f );
            for ( int step = 0; step < 8; ++step )
            {
                that.set_shadow_blur( 2.0f * step );
                that.shadow_offset_x = 3.0f * step - 8.0f;
                that.shadow_offset_y = 2.0f * step - 6.0f;
                that.set_color( fill_style, frand(), frand(), frand(), 0.8f );
                that.begin_path();
                float cx = frange( 0.1f * w, 0.9f * w );
                float cy = frange( 0.1f * h, 0.9f * h );
                float r = frange( 0.05f * w, 0.2f * w );
                that.arc( cx, cy, r, 0.0f, 6.2831f, false );
                that.fill();
                that.stroke_rectangle( cx - r, cy - r, 2.0f * r, 2.0f * r );
            }
            emit( out, that, width, height, "shadows" );
        }

        // Scene: clips, compositing, alpha.
        {
            canvas that( width, height );
            that.set_color( fill_style, 0.2f, 0.4f, 0.8f, 1.0f );
            that.fill_rectangle( 0.0f, 0.0f, w, h );
            that.save();
            that.begin_path();
            that.arc( 0.4f * w, 0.4f * h, 0.3f * w, 0.5f, 4.5f, false );
            that.clip();
            that.set_color( fill_style, 1.0f, 0.0f, 0.0f, 0.9f );
            that.fill_rectangle( 0.0f, 0.0f, w, h );
            that.save();
            that.begin_path();
            that.rectangle( 0.1f * w, 0.1f * h, 0.5f * w, 0.6f * h );
            that.clip();
            that.set_global_alpha( 0.5f );
            that.set_color( fill_style, 0.0f, 1.0f, 0.0f, 0.7f );
            that.fill_rectangle( 0.0f, 0.0f, w, h );
            that.restore();
            that.restore();
            for ( int op = 1; op <= 15; ++op )
            {
                if ( op == 5 || op == 6 || op == 8 || op == 9 )
                    continue; // not valid composite operations
                that.global_composite_operation =
                    static_cast< composite_operation >( op );
                float x = 0.05f * w * op;
                that.set_color( fill_style, frand(), frand(), frand(), 0.75f );
                that.fill_rectangle( x, 0.7f * h, 0.12f * w, 0.25f * h );
                that.draw_image( &source.front(), 24, 16, 24 * 4, x,
                                 0.45f * h, 0.1f * w, 0.1f * h );
            }
            that.global_composite_operation = source_over;
            that.set_global_alpha( 1.0f );
            emit( out, that, width, height, "clipping" );
        }

        // Scene: dashed strokes and arcs, many small primitives.
        {
            canvas that( width, height );
            float dashes[] = { 4.0f, 2.0f, 8.0f, 1.5f };
            that.set_line_dash( dashes, 4 );
            that.set_line_width( 2.5f );
            for ( int step = 0; step < 60; ++step )
            {
                that.begin_path();
                float cx = frange( 0.0f, w );
                float cy = frange( 0.0f, h );
                float r = frange( 1.0f, 0.15f * w );
                that.arc( cx, cy, r, frange( 0.0f, 6.28f ),
                          frange( 0.0f, 12.56f ), frand() < 0.5f );
                that.set_color( stroke_style, frand(), frand(), frand(),
                                frand() );
                that.stroke();
                that.line_dash_offset = step * 0.7f;
            }
            that.set_line_dash( 0, 0 );
            for ( int step = 0; step < 200; ++step )
            {
                that.set_color( fill_style, frand(), frand(), frand(),
                                frand() );
                that.fill_rectangle( frange( -10.0f, w ), frange( -10.0f, h ),
                                     frange( 0.5f, 20.0f ),
                                     frange( 0.5f, 20.0f ) );
            }
            emit( out, that, width, height, "primitives" );
        }

        // Scene: self-intersecting windings and converging geometry.
        {
            canvas that( width, height );
            for ( int star = 0; star < 6; ++star )
            {
                that.begin_path();
                int points = 5 + 2 * star;
                float cx = frange( 0.2f, 0.8f ) * w;
                float cy = frange( 0.2f, 0.8f ) * h;
                float r = frange( 0.1f, 0.3f ) * w;
                for ( int step = 0; step <= 2 * points; ++step )
                {
                    float angle = 3.14159f * static_cast< float >( step ) /
                        static_cast< float >( points );
                    float radius = step % 2 ? 0.45f * r : r;
                    float x = cx + radius * cosf( angle );
                    float y = cy + radius * sinf( angle );
                    if ( !step )
                        that.move_to( x, y );
                    else
                        that.line_to( x, y );
                }
                that.close_path();
                that.fill();
            }
            // Converging/overlapping curves like a zone plate.
            for ( int ring = 0; ring < 24; ++ring )
            {
                that.begin_path();
                float r = 4.0f + 6.0f * ring;
                that.arc( 0.5f * w, 0.5f * h, r, 0.0f, 6.2832f, false );
                that.set_color( fill_style,
                                ( ring % 3 ) * 0.4f,
                                ( ring % 5 ) * 0.2f, 0.5f, 0.9f );
                that.fill();
            }
            emit( out, that, width, height, "windings" );
        }
    }

    // Scene: fully offscreen and degenerate shapes.
    {
        canvas that( 128, 128 );
        that.set_color( fill_style, 1.0f, 0.0f, 0.0f, 1.0f );
        that.fill_rectangle( -300.0f, -300.0f, 200.0f, 200.0f );
        that.fill_rectangle( 300.0f, 300.0f, 200.0f, 200.0f );
        that.fill_rectangle( -300.0f, 50.0f, 600.0f, 20.0f );
        that.fill_rectangle( 50.0f, -300.0f, 20.0f, 600.0f );
        that.begin_path();
        that.rectangle( 400.0f, 400.0f, 100.0f, 100.0f );
        that.fill();
        that.set_shadow_color( 0.0f, 0.0f, 0.0f, 0.5f );
        that.set_shadow_blur( 4.0f );
        that.shadow_offset_x = 400.0f;
        that.fill_rectangle( -100.0f, -100.0f, 50.0f, 50.0f );
        that.translate( 64.0f, 64.0f );
        that.rotate( 0.8f );
        that.set_shadow_blur( 0.0f );
        that.shadow_offset_x = 0.0f;
        that.begin_path();
        that.move_to( 200.0f, 200.0f );
        that.bezier_curve_to( 300.0f, 300.0f, 400.0f, 100.0f,
                              500.0f, 500.0f );
        that.set_line_width( 10.0f );
        that.stroke();
        that.set_transform( 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f );
        that.begin_path();
        that.move_to( 10.0f, 10.0f );
        that.line_to( 10.0f, 10.0f );
        that.fill();
        that.fill_rectangle( 10.0f, 20.0f, 0.0f, 10.0f );
        emit( out, that, 128, 128, "degenerate" );
    }

    // Scene: whole-canvas opaque fills and clears of various extents.
    {
        canvas that( 300, 200 );
        that.set_color( fill_style, 0.1f, 0.2f, 0.3f, 1.0f );
        that.fill_rectangle( 0.0f, 0.0f, 300.0f, 200.0f );
        that.set_color( fill_style, 0.9f, 0.8f, 0.7f, 1.0f );
        that.fill_rectangle( -5.0f, -5.0f, 310.0f, 210.0f );
        that.clear_rectangle( 10.0f, 10.0f, 280.0f, 180.0f );
        that.set_color( fill_style, 0.5f, 0.5f, 0.5f, 0.5f );
        that.fill_rectangle( 0.0f, 0.0f, 300.0f, 200.0f );
        emit( out, that, 300, 200, "large_fills" );
    }

    fclose( out );
    return 0;
}
