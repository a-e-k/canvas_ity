// General-purpose WASM wrapper for canvas_ity library
// Copyright (c) 2024 Andrew Kensler

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/bind.h>
#include <emscripten/val.h>
#endif

#define CANVAS_ITY_IMPLEMENTATION
#include "../src/canvas_ity.hpp"

#include <memory>

class CanvasItyWrapper {
private:
    std::unique_ptr<canvas_ity::canvas> canvas_ptr;
    int width, height;
    std::vector<unsigned char> font_buffer; // Store font data

public:
    CanvasItyWrapper(int w, int h) : width(w), height(h) {
        canvas_ptr.reset(new canvas_ity::canvas(width, height));
    }

    // Path building methods
    void begin_path() {
        canvas_ptr->begin_path();
    }

    void move_to(float x, float y) {
        canvas_ptr->move_to(x, y);
    }

    void line_to(float x, float y) {
        canvas_ptr->line_to(x, y);
    }

    void close_path() {
        canvas_ptr->close_path();
    }

    void bezier_curve_to(float cp1x, float cp1y, float cp2x, float cp2y, float x, float y) {
        canvas_ptr->bezier_curve_to(cp1x, cp1y, cp2x, cp2y, x, y);
    }

    void quadratic_curve_to(float cpx, float cpy, float x, float y) {
        canvas_ptr->quadratic_curve_to(cpx, cpy, x, y);
    }

    void arc(float x, float y, float radius, float start_angle, float end_angle, bool anticlockwise = false) {
        canvas_ptr->arc(x, y, radius, start_angle, end_angle, anticlockwise);
    }

    void arc_to(float x1, float y1, float x2, float y2, float radius) {
        canvas_ptr->arc_to(x1, y1, x2, y2, radius);
    }

    void rect(float x, float y, float w, float h) {
        canvas_ptr->rectangle(x, y, w, h);
    }

    // Fill and stroke methods
    void fill() {
        canvas_ptr->fill();
    }

    void stroke() {
        canvas_ptr->stroke();
    }

    void fill_rect(float x, float y, float w, float h) {
        canvas_ptr->fill_rectangle(x, y, w, h);
    }

    void stroke_rect(float x, float y, float w, float h) {
        canvas_ptr->stroke_rectangle(x, y, w, h);
    }

    void clear_rect(float x, float y, float w, float h) {
        canvas_ptr->clear_rectangle(x, y, w, h);
    }

    // Style methods
    void set_fill_color(float r, float g, float b, float a) {
        canvas_ptr->set_color(canvas_ity::fill_style, r, g, b, a);
    }

    void set_stroke_color(float r, float g, float b, float a) {
        canvas_ptr->set_color(canvas_ity::stroke_style, r, g, b, a);
    }

    void set_line_width(float width) {
        canvas_ptr->set_line_width(width);
    }

    void set_line_cap(int cap) {
        switch (cap) {
            case 0: canvas_ptr->line_cap = canvas_ity::butt; break;
            case 1: canvas_ptr->line_cap = canvas_ity::circle; break;
            case 2: canvas_ptr->line_cap = canvas_ity::square; break;
        }
    }

    void set_line_join(int join) {
        switch (join) {
            case 0: canvas_ptr->line_join = canvas_ity::bevel; break;
            case 1: canvas_ptr->line_join = canvas_ity::rounded; break;
            case 2: canvas_ptr->line_join = canvas_ity::miter; break;
        }
    }

    void set_line_dash(emscripten::val segments) {
        static std::vector<float> dash_segments;
        dash_segments.clear();
        
        if (!segments.isUndefined() && !segments.isNull()) {
            int length = segments["length"].as<int>();
            for (int i = 0; i < length; i++) {
                dash_segments.push_back(segments[i].as<float>());
            }
        }
        
        canvas_ptr->set_line_dash(dash_segments.data(), dash_segments.size());
    }

    void set_line_dash_offset(float offset) {
        canvas_ptr->line_dash_offset = offset;
    }

    // Shadow methods
    void set_shadow_color(float r, float g, float b, float a) {
        canvas_ptr->set_shadow_color(r, g, b, a);
    }

    void set_shadow_blur(float blur) {
        canvas_ptr->set_shadow_blur(blur);
    }

    void set_shadow_offset(float x, float y) {
        canvas_ptr->shadow_offset_x = x;
        canvas_ptr->shadow_offset_y = y;
    }

    // Gradient methods
    void set_linear_gradient_fill(float x0, float y0, float x1, float y1) {
        canvas_ptr->set_linear_gradient(canvas_ity::fill_style, x0, y0, x1, y1);
    }

    void set_linear_gradient_stroke(float x0, float y0, float x1, float y1) {
        canvas_ptr->set_linear_gradient(canvas_ity::stroke_style, x0, y0, x1, y1);
    }

    void add_color_stop_fill(float offset, float r, float g, float b, float a) {
        canvas_ptr->add_color_stop(canvas_ity::fill_style, offset, r, g, b, a);
    }

    void add_color_stop_stroke(float offset, float r, float g, float b, float a) {
        canvas_ptr->add_color_stop(canvas_ity::stroke_style, offset, r, g, b, a);
    }

    void set_radial_gradient_fill(float start_x, float start_y, float start_radius,
                                  float end_x, float end_y, float end_radius) {
        canvas_ptr->set_radial_gradient(canvas_ity::fill_style, start_x, start_y, start_radius,
                                       end_x, end_y, end_radius);
    }

    void set_radial_gradient_stroke(float start_x, float start_y, float start_radius,
                                    float end_x, float end_y, float end_radius) {
        canvas_ptr->set_radial_gradient(canvas_ity::stroke_style, start_x, start_y, start_radius,
                                       end_x, end_y, end_radius);
    }

    void set_pattern_fill(uintptr_t buffer_ptr, int width, int height, int stride, int repetition) {
        if (buffer_ptr == 0 || width <= 0 || height <= 0) {
            return;
        }
        
        canvas_ity::repetition_style rep_style;
        switch (repetition) {
            case 0: rep_style = canvas_ity::repeat; break;
            case 1: rep_style = canvas_ity::repeat_x; break;
            case 2: rep_style = canvas_ity::repeat_y; break;
            case 3: rep_style = canvas_ity::no_repeat; break;
            default: rep_style = canvas_ity::repeat; break;
        }
        
        unsigned char* image_buffer = reinterpret_cast<unsigned char*>(buffer_ptr);
        canvas_ptr->set_pattern(canvas_ity::fill_style, image_buffer, width, height, stride, rep_style);
    }

    void set_pattern_stroke(uintptr_t buffer_ptr, int width, int height, int stride, int repetition) {
        if (buffer_ptr == 0 || width <= 0 || height <= 0) {
            return;
        }
        
        canvas_ity::repetition_style rep_style;
        switch (repetition) {
            case 0: rep_style = canvas_ity::repeat; break;
            case 1: rep_style = canvas_ity::repeat_x; break;
            case 2: rep_style = canvas_ity::repeat_y; break;
            case 3: rep_style = canvas_ity::no_repeat; break;
            default: rep_style = canvas_ity::repeat; break;
        }
        
        unsigned char* image_buffer = reinterpret_cast<unsigned char*>(buffer_ptr);
        canvas_ptr->set_pattern(canvas_ity::stroke_style, image_buffer, width, height, stride, rep_style);
    }

    // Composite operation
    void set_global_composite_operation(int op) {
        switch (op) {
            case 0: canvas_ptr->global_composite_operation = canvas_ity::source_over; break;
            case 1: canvas_ptr->global_composite_operation = canvas_ity::source_atop; break;
            case 2: canvas_ptr->global_composite_operation = canvas_ity::source_in; break;
            case 3: canvas_ptr->global_composite_operation = canvas_ity::source_out; break;
            case 4: canvas_ptr->global_composite_operation = canvas_ity::destination_over; break;
            case 5: canvas_ptr->global_composite_operation = canvas_ity::destination_atop; break;
            case 6: canvas_ptr->global_composite_operation = canvas_ity::destination_in; break;
            case 7: canvas_ptr->global_composite_operation = canvas_ity::destination_out; break;
            case 8: canvas_ptr->global_composite_operation = canvas_ity::lighter; break;
            case 9: canvas_ptr->global_composite_operation = canvas_ity::source_copy; break;
            case 10: canvas_ptr->global_composite_operation = canvas_ity::exclusive_or; break;
        }
    }

    // Transform methods
    void translate(float x, float y) {
        canvas_ptr->translate(x, y);
    }

    void rotate(float angle) {
        canvas_ptr->rotate(angle);
    }

    void scale(float x, float y) {
        canvas_ptr->scale(x, y);
    }

    void save() {
        canvas_ptr->save();
    }

    void restore() {
        canvas_ptr->restore();
    }

    void set_transform(float a, float b, float c, float d, float e, float f) {
        canvas_ptr->set_transform(a, b, c, d, e, f);
    }

    // Clipping
    void clip() {
        canvas_ptr->clip();
    }

    // Compositing
    void set_global_alpha(float alpha) {
        canvas_ptr->set_global_alpha(alpha);
    }

    // Image drawing
    void draw_image(uintptr_t buffer_ptr, int width, int height, int stride,
                   float x, float y, float to_width, float to_height) {
        if (buffer_ptr == 0 || width <= 0 || height <= 0) {
            return;
        }
        
        unsigned char* image_buffer = reinterpret_cast<unsigned char*>(buffer_ptr);
        canvas_ptr->draw_image(image_buffer, width, height, stride, x, y, to_width, to_height);
    }

    // Canvas management
    void clear_canvas() {
        canvas_ptr->clear_rectangle(0, 0, width, height);
    }

    // Text rendering methods  
    bool set_font(uintptr_t buffer_ptr, int length, float size) {
        if (buffer_ptr == 0 || length <= 0) {
            return false;
        }
        
        // Resize our buffer and copy the data from memory
        font_buffer.resize(length);
        unsigned char* src_buffer = reinterpret_cast<unsigned char*>(buffer_ptr);
        
        for (int i = 0; i < length; i++) {
            font_buffer[i] = src_buffer[i];
        }
        
        return canvas_ptr->set_font(font_buffer.data(), length, size);
    }
    
    void fill_text(const std::string& text, float x, float y, float max_width = 1.0e30f) {
        canvas_ptr->fill_text(text.c_str(), x, y, max_width);
    }
    
    void fill_text_simple(const std::string& text, float x, float y) {
        canvas_ptr->fill_text(text.c_str(), x, y, 1.0e30f);
    }
    
    void stroke_text(const std::string& text, float x, float y, float max_width = 1.0e30f) {
        canvas_ptr->stroke_text(text.c_str(), x, y, max_width);
    }
    
    void stroke_text_simple(const std::string& text, float x, float y) {
        canvas_ptr->stroke_text(text.c_str(), x, y, 1.0e30f);
    }
    
    float measure_text(const std::string& text) {
        return canvas_ptr->measure_text(text.c_str());
    }
    
    void set_text_align(int align) {
        switch (align) {
            case 0: canvas_ptr->text_align = canvas_ity::leftward; break;
            case 1: canvas_ptr->text_align = canvas_ity::rightward; break;
            case 2: canvas_ptr->text_align = canvas_ity::center; break;
            case 3: canvas_ptr->text_align = canvas_ity::start; break;
            case 4: canvas_ptr->text_align = canvas_ity::ending; break;
        }
    }
    
    void set_text_baseline(int baseline) {
        switch (baseline) {
            case 0: canvas_ptr->text_baseline = canvas_ity::alphabetic; break;
            case 1: canvas_ptr->text_baseline = canvas_ity::top; break;
            case 2: canvas_ptr->text_baseline = canvas_ity::middle; break;
            case 3: canvas_ptr->text_baseline = canvas_ity::bottom; break;
            case 4: canvas_ptr->text_baseline = canvas_ity::hanging; break;
            case 5: canvas_ptr->text_baseline = canvas_ity::ideographic; break;
        }
    }

    // Get image data as RGBA bytes
    uintptr_t getImageData() {
        static std::vector<unsigned char> image_data;
        image_data.resize(width * height * 4);
        canvas_ptr->get_image_data(image_data.data(), width, height, width * 4, 0, 0);
        return reinterpret_cast<uintptr_t>(image_data.data());
    }

    int getWidth() const { return width; }
    int getHeight() const { return height; }
};

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_BINDINGS(canvas_ity_module) {
    emscripten::class_<CanvasItyWrapper>("CanvasIty")
        .constructor<int, int>()
        // Path methods
        .function("begin_path", &CanvasItyWrapper::begin_path)
        .function("move_to", &CanvasItyWrapper::move_to)
        .function("line_to", &CanvasItyWrapper::line_to)
        .function("close_path", &CanvasItyWrapper::close_path)
        .function("bezier_curve_to", &CanvasItyWrapper::bezier_curve_to)
        .function("quadratic_curve_to", &CanvasItyWrapper::quadratic_curve_to)
        .function("arc", &CanvasItyWrapper::arc)
        .function("arc_to", &CanvasItyWrapper::arc_to)
        .function("rect", &CanvasItyWrapper::rect)
        // Fill and stroke methods
        .function("fill", &CanvasItyWrapper::fill)
        .function("stroke", &CanvasItyWrapper::stroke)
        .function("fill_rect", &CanvasItyWrapper::fill_rect)
        .function("stroke_rect", &CanvasItyWrapper::stroke_rect)
        .function("clear_rect", &CanvasItyWrapper::clear_rect)
        // Style methods
        .function("set_fill_color", &CanvasItyWrapper::set_fill_color)
        .function("set_stroke_color", &CanvasItyWrapper::set_stroke_color)
        .function("set_line_width", &CanvasItyWrapper::set_line_width)
        .function("set_line_cap", &CanvasItyWrapper::set_line_cap)
        .function("set_line_join", &CanvasItyWrapper::set_line_join)
        .function("set_line_dash", &CanvasItyWrapper::set_line_dash)
        .function("set_line_dash_offset", &CanvasItyWrapper::set_line_dash_offset)
        // Shadow methods
        .function("set_shadow_color", &CanvasItyWrapper::set_shadow_color)
        .function("set_shadow_blur", &CanvasItyWrapper::set_shadow_blur)
        .function("set_shadow_offset", &CanvasItyWrapper::set_shadow_offset)
        // Gradient methods
        .function("set_linear_gradient_fill", &CanvasItyWrapper::set_linear_gradient_fill)
        .function("set_linear_gradient_stroke", &CanvasItyWrapper::set_linear_gradient_stroke)
        .function("set_radial_gradient_fill", &CanvasItyWrapper::set_radial_gradient_fill)
        .function("set_radial_gradient_stroke", &CanvasItyWrapper::set_radial_gradient_stroke)
        .function("add_color_stop_fill", &CanvasItyWrapper::add_color_stop_fill)
        .function("add_color_stop_stroke", &CanvasItyWrapper::add_color_stop_stroke)
        .function("set_pattern_fill", &CanvasItyWrapper::set_pattern_fill)
        .function("set_pattern_stroke", &CanvasItyWrapper::set_pattern_stroke)
        // Composite operation
        .function("set_global_composite_operation", &CanvasItyWrapper::set_global_composite_operation)
        // Transform methods
        .function("translate", &CanvasItyWrapper::translate)
        .function("rotate", &CanvasItyWrapper::rotate)
        .function("scale", &CanvasItyWrapper::scale)
        .function("set_transform", &CanvasItyWrapper::set_transform)
        .function("save", &CanvasItyWrapper::save)
        .function("restore", &CanvasItyWrapper::restore)
        // Clipping
        .function("clip", &CanvasItyWrapper::clip)
        // Compositing
        .function("set_global_alpha", &CanvasItyWrapper::set_global_alpha)
        // Image drawing
        .function("draw_image", &CanvasItyWrapper::draw_image)
        // Canvas management
        .function("clear_canvas", &CanvasItyWrapper::clear_canvas)
        .function("getImageData", &CanvasItyWrapper::getImageData)
        .function("getWidth", &CanvasItyWrapper::getWidth)
        .function("getHeight", &CanvasItyWrapper::getHeight)
        // Text rendering methods
        .function("set_font", &CanvasItyWrapper::set_font)
        .function("fill_text", &CanvasItyWrapper::fill_text_simple)
        .function("fill_text_with_width", &CanvasItyWrapper::fill_text)
        .function("stroke_text", &CanvasItyWrapper::stroke_text_simple)
        .function("stroke_text_with_width", &CanvasItyWrapper::stroke_text)
        .function("measure_text", &CanvasItyWrapper::measure_text)
        .function("set_text_align", &CanvasItyWrapper::set_text_align)
        .function("set_text_baseline", &CanvasItyWrapper::set_text_baseline);
}
#endif

// C-style API for simple usage
extern "C" {
    static CanvasItyWrapper* canvas = nullptr;

    EMSCRIPTEN_KEEPALIVE
    void init_canvas(int width, int height) {
        if (canvas) delete canvas;
        canvas = new CanvasItyWrapper(width, height);
    }

    EMSCRIPTEN_KEEPALIVE
    void destroy_canvas() {
        if (canvas) {
            delete canvas;
            canvas = nullptr;
        }
    }

    EMSCRIPTEN_KEEPALIVE
    uintptr_t get_image_data() {
        if (canvas) {
            return canvas->getImageData();
        }
        return 0;
    }

    EMSCRIPTEN_KEEPALIVE
    int get_width() {
        return canvas ? canvas->getWidth() : 0;
    }

    EMSCRIPTEN_KEEPALIVE
    int get_height() {
        return canvas ? canvas->getHeight() : 0;
    }

    // Path methods for C API
    EMSCRIPTEN_KEEPALIVE
    void begin_path() { if (canvas) canvas->begin_path(); }

    EMSCRIPTEN_KEEPALIVE
    void move_to(float x, float y) { if (canvas) canvas->move_to(x, y); }

    EMSCRIPTEN_KEEPALIVE
    void line_to(float x, float y) { if (canvas) canvas->line_to(x, y); }

    EMSCRIPTEN_KEEPALIVE
    void close_path() { if (canvas) canvas->close_path(); }

    EMSCRIPTEN_KEEPALIVE
    void fill() { if (canvas) canvas->fill(); }

    EMSCRIPTEN_KEEPALIVE
    void stroke() { if (canvas) canvas->stroke(); }

    EMSCRIPTEN_KEEPALIVE
    void set_fill_color(float r, float g, float b, float a) {
        if (canvas) canvas->set_fill_color(r, g, b, a);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_stroke_color(float r, float g, float b, float a) {
        if (canvas) canvas->set_stroke_color(r, g, b, a);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_line_width(float width) {
        if (canvas) canvas->set_line_width(width);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_line_join(int join) {
        if (canvas) canvas->set_line_join(join);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_line_cap(int cap) {
        if (canvas) canvas->set_line_cap(cap);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_shadow_blur(float blur) {
        if (canvas) canvas->set_shadow_blur(blur);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_shadow_offset(float x, float y) {
        if (canvas) canvas->set_shadow_offset(x, y);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_shadow_color(float r, float g, float b, float a) {
        if (canvas) canvas->set_shadow_color(r, g, b, a);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_linear_gradient_fill(float x0, float y0, float x1, float y1) {
        if (canvas) canvas->set_linear_gradient_fill(x0, y0, x1, y1);
    }

    EMSCRIPTEN_KEEPALIVE
    void add_color_stop_fill(float offset, float r, float g, float b, float a) {
        if (canvas) canvas->add_color_stop_fill(offset, r, g, b, a);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_radial_gradient_fill(float start_x, float start_y, float start_radius,
                                  float end_x, float end_y, float end_radius) {
        if (canvas) canvas->set_radial_gradient_fill(start_x, start_y, start_radius,
                                                     end_x, end_y, end_radius);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_radial_gradient_stroke(float start_x, float start_y, float start_radius,
                                    float end_x, float end_y, float end_radius) {
        if (canvas) canvas->set_radial_gradient_stroke(start_x, start_y, start_radius,
                                                       end_x, end_y, end_radius);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_pattern_fill(uintptr_t buffer_ptr, int width, int height, int stride, int repetition) {
        if (canvas) canvas->set_pattern_fill(buffer_ptr, width, height, stride, repetition);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_pattern_stroke(uintptr_t buffer_ptr, int width, int height, int stride, int repetition) {
        if (canvas) canvas->set_pattern_stroke(buffer_ptr, width, height, stride, repetition);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_global_composite_operation(int op) {
        if (canvas) canvas->set_global_composite_operation(op);
    }

    EMSCRIPTEN_KEEPALIVE
    void fill_rect(float x, float y, float w, float h) {
        if (canvas) canvas->fill_rect(x, y, w, h);
    }

    EMSCRIPTEN_KEEPALIVE
    void clear_canvas() {
        if (canvas) canvas->clear_canvas();
    }

    EMSCRIPTEN_KEEPALIVE
    void set_line_dash(emscripten::val segments) {
        if (canvas) canvas->set_line_dash(segments);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_line_dash_offset(float offset) {
        if (canvas) canvas->set_line_dash_offset(offset);
    }

    // Transform C-style API
    EMSCRIPTEN_KEEPALIVE
    void set_transform(float a, float b, float c, float d, float e, float f) {
        if (canvas) canvas->set_transform(a, b, c, d, e, f);
    }

    // Clipping C-style API
    EMSCRIPTEN_KEEPALIVE
    void clip() {
        if (canvas) canvas->clip();
    }

    // Compositing C-style API
    EMSCRIPTEN_KEEPALIVE
    void set_global_alpha(float alpha) {
        if (canvas) canvas->set_global_alpha(alpha);
    }

    // Image drawing C-style API
    EMSCRIPTEN_KEEPALIVE
    void draw_image(uintptr_t buffer_ptr, int width, int height, int stride,
                   float x, float y, float to_width, float to_height) {
        if (canvas) {
            canvas->draw_image(buffer_ptr, width, height, stride, x, y, to_width, to_height);
        }
    }

    // Text rendering C-style API
    EMSCRIPTEN_KEEPALIVE
    bool set_font_from_buffer(uintptr_t buffer_ptr, int length, float size) {
        if (canvas && buffer_ptr) {
            return canvas->set_font(buffer_ptr, length, size);
        }
        return false;
    }

    EMSCRIPTEN_KEEPALIVE
    void fill_text(const char* text, float x, float y, float max_width) {
        if (canvas && text) {
            canvas->fill_text(std::string(text), x, y, max_width);
        }
    }

    EMSCRIPTEN_KEEPALIVE
    void stroke_text(const char* text, float x, float y, float max_width) {
        if (canvas && text) {
            canvas->stroke_text(std::string(text), x, y, max_width);
        }
    }

    EMSCRIPTEN_KEEPALIVE
    float measure_text(const char* text) {
        if (canvas && text) {
            return canvas->measure_text(std::string(text));
        }
        return 0.0f;
    }

    EMSCRIPTEN_KEEPALIVE
    void set_text_align(int align) {
        if (canvas) canvas->set_text_align(align);
    }

    EMSCRIPTEN_KEEPALIVE
    void set_text_baseline(int baseline) {
        if (canvas) canvas->set_text_baseline(baseline);
    }
}
