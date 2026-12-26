// Source: bun-v1.5.0 src/css/properties/background.rs | Eco: standalone
import css from "../css_parser.zig";

const Property = css.Property;
const VendorPrefix = css.VendorPrefix;
const SmallList = css.SmallList;
const Printer = css.Printer;
const PrintErr = css.PrintErr;

const LengthPercentageOrAuto = css.css_values.length.LengthPercentageOrAuto;
const Image = css.css_values.image.Image;
const CssColor = css.css_values.color.CssColor;
const Ratio = css.css_values.ratio.Ratio;
const HorizontalPosition = css.css_values.position.HorizontalPosition;
const VerticalPosition = css.css_values.position.VerticalPosition;

const Position = css.css_values.position.Position;

struct OptValDeinitWithAllocGuard<T: type> {
    val: T?,
    alloc: Allocator,

    ~init() {
        if (*v := _.val) {
            v.deinit(_.alloc);
        }
    }
}

struct ClipsDeinitGuard {
    val: ClipsAndPrefix?,
    alloc: Allocator,

    ~init() {
        if (_.val != null) {
            const c = &_.val.?;
            c[0].deinit(_.alloc);
        }
    }
}

struct ClearListsGuard {
    images: *css.SmallList(Image, 1)!,
    x_positions: *css.SmallList(HorizontalPosition, 1)!,
    y_positions: *css.SmallList(VerticalPosition, 1)!,
    repeats: *css.SmallList(BackgroundRepeat, 1)!,
    sizes: *css.SmallList(BackgroundSize, 1)!,
    attachments: *css.SmallList(BackgroundAttachment, 1)!,
    origins: *css.SmallList(BackgroundOrigin, 1)!,
    clips: *ClipsAndPrefix!,

    ~init() {
        unsafe {
            _.images.clearRetainingCapacity();
            _.x_positions.clearRetainingCapacity();
            _.y_positions.clearRetainingCapacity();
            _.repeats.clearRetainingCapacity();
            _.sizes.clearRetainingCapacity();
            _.attachments.clearRetainingCapacity();
            _.origins.clearRetainingCapacity();
            _.clips.*[0].clearRetainingCapacity();
        }
    }
}

/// A value for the [background](https://www.w3.org/TR/css-backgrounds-3/#background) shorthand property.
pub struct Background {
    /// The background image.
    image: Image,
    /// The background color.
    color: CssColor,
    /// The background position.
    position: BackgroundPosition,
    /// How the background image should repeat.
    repeat: BackgroundRepeat,
    /// The size of the background image.
    size: BackgroundSize,
    /// The background attachment.
    attachment: BackgroundAttachment,
    /// The background origin.
    origin: BackgroundOrigin,
    /// How the background should be clipped.
    clip: BackgroundClip,

    fn deinit(_: *@This(), _: Allocator) {
        // TODO: implement this
        // not necessary right now because all allocations in CSS parser are in arena
    }

    static fn parse(input: *css.Parser): css.Result(@This()) {
        let color: CssColor? = null;
        let position: BackgroundPosition? = null;
        let size: BackgroundSize? = null;
        let image: Image? = null;
        let repeat: BackgroundRepeat? = null;
        let attachment: BackgroundAttachment? = null;
        let origin: BackgroundOrigin? = null;
        let clip: BackgroundClip? = null;

        while (true) {
            // TODO: only allowed on the last background.
            if (color == null) {
                if (value := input.tryParse(CssColor.parse, {}).asValue()) {
                    color = value;
                    continue;
                }
            }

            if (position == null) {
                if (value := input.tryParse(BackgroundPosition.parse, {}).asValue()) {
                    position = value;

                    size = input.tryParse(struct {
                        static fn parse(i: *css.Parser): css.Result(BackgroundSize) {
                            if (e := i.expectDelim('/').asErr()) return { err: e };
                            return BackgroundSize.parse(i);
                        }
                    }.parse, {}).asValue();

                    continue;
                }
            }

            if (image == null) {
                if (value := input.tryParse(Image.parse, {}).asValue()) {
                    image = value;
                    continue;
                }
            }

            if (repeat == null) {
                if (value := input.tryParse(BackgroundRepeat.parse, {}).asValue()) {
                    repeat = value;
                    continue;
                }
            }

            if (attachment == null) {
                if (value := input.tryParse(BackgroundAttachment.parse, {}).asValue()) {
                    attachment = value;
                    continue;
                }
            }

            if (origin == null) {
                if (value := input.tryParse(BackgroundOrigin.parse, {}).asValue()) {
                    origin = value;
                    continue;
                }
            }

            if (clip == null) {
                if (value := input.tryParse(BackgroundClip.parse, {}).asValue()) {
                    clip = value;
                    continue;
                }
            }

            break;
        }

        if (clip == null) {
            if (o := origin) {
                clip = @as(BackgroundClip, @enumFromInt(@intFromEnum(o)));
            }
        }

        return { result: {
            image: image ?? Image.default(),
            color: color ?? CssColor.default(),
            position: position ?? BackgroundPosition.default(),
            repeat: repeat ?? BackgroundRepeat.default(),
            size: size ?? BackgroundSize.default(),
            attachment: attachment ?? BackgroundAttachment.default(),
            origin: origin ?? .@"padding-box",
            clip: clip ?? .@"border-box",
        } };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        let has_output = false;

        if (!_.color.eql(&CssColor.default())) {
            _.color.toCss(dest)?;
            has_output = true;
        }

        if (!_.image.eql(&Image.default())) {
            if (has_output) dest.writeStr(" ")?;
            _.image.toCss(dest)?;
            has_output = true;
        }

        const position: Position = _.position.intoPosition();
        if (!position.isZero() || !_.size.eql(&BackgroundSize.default())) {
            if (has_output) {
                dest.writeStr(" ")?;
            }
            position.toCss(dest)?;

            if (!_.size.eql(&BackgroundSize.default())) {
                dest.delim('/', true)?;
                _.size.toCss(dest)?;
            }

            has_output = true;
        }

        if (!_.repeat.eql(&BackgroundRepeat.default())) {
            if (has_output) dest.writeStr(" ")?;
            _.repeat.toCss(dest)?;
            has_output = true;
        }

        if (!_.attachment.eql(&BackgroundAttachment.default())) {
            if (has_output) dest.writeStr(" ")?;
            _.attachment.toCss(dest)?;
            has_output = true;
        }

        const output_padding_box = !_.origin.eql(&BackgroundOrigin.@"padding-box") ||
            (!_.clip.eqlOrigin(&BackgroundOrigin.@"border-box") && _.clip.isBackgroundBox());

        if (output_padding_box) {
            if (has_output) dest.writeStr(" ")?;
            _.origin.toCss(dest)?;
            has_output = true;
        }

        if ((output_padding_box && !_.clip.eqlOrigin(&_.origin)) ||
            !_.clip.eqlOrigin(&BackgroundOrigin.@"border-box"))
        {
            if (has_output) dest.writeStr(" ")?;

            _.clip.toCss(dest)?;
            has_output = true;
        }

        // If nothing was output, then this is the initial value, e.g. background: transparent
        if (!has_output) {
            if (dest.minify) {
                // `0 0` is the shortest valid background value
                _.position.toCss(dest)?;
            } else {
                dest.writeStr("none")?;
            }
        }
    }

    static fn getImage(this_bg: *const @This()): *const Image {
        return &this_bg.image;
    }

    fn withImage(allocator: Allocator, image: Image): @This() {
        let ret = _;
        ret.image = .none;
        ret = ret.deepClone(allocator);
        ret.image = image;
        return ret;
    }

    fn getFallback(allocator: Allocator, kind: css.ColorFallbackKind): Background {
        let ret: Background = _;
        // Dummy values for the clone
        ret.color = CssColor.default();
        ret.image = Image.default();
        ret = ret.deepClone(allocator);
        ret.color = _.color.getFallback(allocator, kind);
        ret.image = _.image.getFallback(allocator, kind);
        return ret;
    }

    fn getNecessaryFallbacks(targets: css.targets.Targets): css.ColorFallbackKind {
        return bun.bits.@"or"(
            css.ColorFallbackKind,
            _.color.getNecessaryFallbacks(targets),
            _.getImage().getNecessaryFallbacks(targets),
        );
    }

    inline fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }
}

pub struct BackgroundSizeExplicit {
    /// The width of the background.
    width: css.css_values.length.LengthPercentageOrAuto,
    /// The height of the background.
    height: css.css_values.length.LengthPercentageOrAuto,

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    pub inline fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }
}

/// A value for the [background-size](https://www.w3.org/TR/css-backgrounds-3/#background-size) property.
pub union(enum) BackgroundSize {
    /// An explicit background size.
    explicit: BackgroundSizeExplicit,
    /// The `cover` keyword. Scales the background image to cover both the width and height of the element.
    cover: void,
    /// The `contain` keyword. Scales the background image so that it fits within the element.
    contain: void,

    static fn parse(input: *css.Parser): css.Result(@This()) {
        if (width := input.tryParse(LengthPercentageOrAuto.parse, {}).asValue()) {
            const height = input.tryParse(LengthPercentageOrAuto.parse, {}).unwrapOr(.auto);
            return { result: { explicit: { width: width, height: height } } };
        }

        const location = input.currentSourceLocation();
        const ident = switch (input.expectIdent()) {
            .result => |v| v,
            .err => |e| return { err: e },
        };

        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "cover")) {
            return { result: .cover };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "contain")) {
            return { result: .contain };
        } else {
            return { err: location.newBasicUnexpectedTokenError({ ident: ident }) };
        }
    }

    pub fn toCss(dest: *Printer): PrintErr!void {
        return switch (_) {
            .cover => dest.writeStr("cover"),
            .contain => dest.writeStr("contain"),
            .explicit => |explicit| {
                explicit.width.toCss(dest)?;
                if (explicit.height != .auto) {
                    dest.writeStr(" ")?;
                    explicit.height.toCss(dest)?;
                }
                return;
            },
        };
    }

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    static fn default(): @This() {
        return BackgroundSize{ explicit: {
            width: .auto,
            height: .auto,
        } };
    }

    pub inline fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }
}

/// A value for the [background-position](https://drafts.csswg.org/css-backgrounds/#background-position) shorthand property.
pub struct BackgroundPosition {
    /// The x-position.
    x: HorizontalPosition,
    /// The y-position.
    y: VerticalPosition,

    const PropertyFieldMap = {
        x: css.PropertyIdTag.@"background-position-x",
        y: css.PropertyIdTag.@"background-position-y",
    };

    static fn parse(input: *css.Parser): css.Result(@This()) {
        const pos = switch (css.css_values.position.Position.parse(input)) {
            .result => |v| v,
            .err => |e| return { err: e },
        };
        return { result: BackgroundPosition.fromPosition(pos) };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        const pos = _.intoPosition();
        return pos.toCss(dest);
    }

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    static fn default(): @This() {
        return BackgroundPosition.fromPosition(Position.default());
    }

    static fn fromPosition(pos: Position): BackgroundPosition {
        return BackgroundPosition{ .x = pos.x, .y = pos.y };
    }

    fn intoPosition(): Position {
        return Position{ .x = _.x, .y = _.y };
    }

    pub inline fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }
}


pub enum BackgroundRepeatKeyword {
    repeat,
    space,
    round,
    @"no-repeat",

    const css_impl = css.DefineEnumProperty(@This());
    pub const eql = css_impl.eql;
    pub const hash = css_impl.hash;
    pub const parse = css_impl.parse;
    pub const toCss = css_impl.toCss;
    pub const deepClone = css_impl.deepClone;
}

/// A value for the [background-repeat](https://www.w3.org/TR/css-backgrounds-3/#background-repeat) property.
pub struct BackgroundRepeat {
    /// A repeat style for the x direction.
    x: BackgroundRepeatKeyword,
    /// A repeat style for the y direction.
    y: BackgroundRepeatKeyword,

    static fn default(): @This() {
        return BackgroundRepeat{
            x: .repeat,
            y: .repeat,
        };
    }

    static fn parse(input: *css.Parser): css.Result(@This()) {
        const state = input.state();
        const ident = switch (input.expectIdent()) {
            .result => |v| v,
            .err => |e| return { err: e },
        };

        if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "repeat-x")) {
            return { result: { x: .repeat, y: .@"no-repeat" } };
        } else if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(ident, "repeat-y")) {
            return { result: { x: .@"no-repeat", y: .repeat } };
        }

        input.reset(&state);

        const x = switch (@call(.auto, @field(BackgroundRepeatKeyword, "parse"), .{input})) {
            .result => |v| v,
            .err => |e| return { err: e },
        };

        const y = input.tryParse(BackgroundRepeatKeyword.parse, {}).unwrapOr(x);

        return { result: { x: x, y: y } };
    }

    fn toCss(dest: *Printer): PrintErr!void {
        const Repeat = BackgroundRepeatKeyword.repeat;
        const NoRepeat = BackgroundRepeatKeyword.@"no-repeat";

        if (_.x == Repeat && _.y == NoRepeat) {
            return dest.writeStr("repeat-x");
        } else if (_.x == NoRepeat && _.y == Repeat) {
            return dest.writeStr("repeat-y");
        } else {
            _.x.toCss(dest)?;
            if (_.y != _.x) {
                dest.writeStr(" ")?;
                _.y.toCss(dest)?;
            }
        }
    }

    pub static fn eql(lhs: *const @This(), rhs: *const @This()): bool {
        return css.implementEql(@This(), lhs, rhs);
    }

    fn deepClone(allocator: Allocator): @This() {
        const s = _;
        return css.implementDeepClone(@This(), &s, allocator);
    }
}


/// A value for the [background-attachment](https://www.w3.org/TR/css-backgrounds-3/#background-attachment) property.
pub enum BackgroundAttachment {
    /// The background scrolls with the container.
    scroll,
    /// The background is fixed to the viewport.
    fixed,
    /// The background is fixed with regard to the element's contents.
    local,

    const css_impl = css.DefineEnumProperty(@This());
    pub const eql = css_impl.eql;
    pub const hash = css_impl.hash;
    pub const parse = css_impl.parse;
    pub const toCss = css_impl.toCss;
    pub const deepClone = css_impl.deepClone;

    static fn default(): @This() {
        return .scroll;
    }
}

/// A value for the [background-origin](https://www.w3.org/TR/css-backgrounds-3/#background-origin) property.
pub enum BackgroundOrigin {
    /// The position is relative to the border box.
    @"border-box",
    /// The position is relative to the padding box.
    @"padding-box",
    /// The position is relative to the content box.
    @"content-box",

    const css_impl = css.DefineEnumProperty(@This());
    pub const eql = css_impl.eql;
    pub const hash = css_impl.hash;
    pub const parse = css_impl.parse;
    pub const toCss = css_impl.toCss;
    pub const deepClone = css_impl.deepClone;
}

/// A value for the [background-clip](https://drafts.csswg.org/css-backgrounds-4/#background-clip) property.
pub enum BackgroundClip {
    /// The background is clipped to the border box.
    @"border-box",
    /// The background is clipped to the padding box.
    @"padding-box",
    /// The background is clipped to the content box.
    @"content-box",
    /// The background is clipped to the area painted by the border.
    border,
    /// The background is clipped to the text content of the element.
    text,

    const css_impl = css.DefineEnumProperty(@This());
    pub const eql = css_impl.eql;
    pub const hash = css_impl.hash;
    pub const parse = css_impl.parse;
    pub const toCss = css_impl.toCss;
    pub const deepClone = css_impl.deepClone;

    static fn default(): BackgroundClip {
        return .@"border-box";
    }

    fn eqlOrigin(other: *const BackgroundOrigin): bool {
        return switch (_) {
            .@"border-box" => other.* == .@"border-box",
            .@"padding-box" => other.* == .@"padding-box",
            .@"content-box" => other.* == .@"content-box",
            else => false,
        };
    }

    fn isBackgroundBox(): bool {
        return switch (_) {
            .@"border-box", .@"padding-box", .@"content-box" => true,
            else => false,
        };
    }
}

/// A value for the [aspect-ratio](https://drafts.csswg.org/css-sizing-4/#aspect-ratio) property.
pub struct AspectRatio {
    /// The `auto` keyword.
    auto: bool,
    /// A preferred aspect ratio for the box, specified as width / height.
    ratio: Ratio?,
}

@packed(u16) pub struct BackgroundProperty {
    color: bool = false,
    image: bool = false,
    @"position-x": bool = false,
    @"position-y": bool = false,
    repeat: bool = false,
    size: bool = false,
    attachment: bool = false,
    origin: bool = false,
    clip: bool = false,
    __unused: u7 = 0,

    pub const @"background-color" = BackgroundProperty{ .color = true };
    pub const @"background-image" = BackgroundProperty{ .image = true };
    pub const @"background-position-x" = BackgroundProperty{ .@"position-x" = true };
    pub const @"background-position-y" = BackgroundProperty{ .@"position-y" = true };
    pub const @"background-position" = BackgroundProperty{ .@"position-x" = true, .@"position-y" = true };
    pub const @"background-repeat" = BackgroundProperty{ .repeat = true };
    pub const @"background-size" = BackgroundProperty{ .size = true };
    pub const @"background-attachment" = BackgroundProperty{ .attachment = true };
    pub const @"background-origin" = BackgroundProperty{ .origin = true };
    pub const @"background-clip" = BackgroundProperty{ .clip = true };

    pub const background = BackgroundProperty{
        .color = true,
        .image = true,
        .@"position-x" = true,
        .@"position-y" = true,
        .repeat = true,
        .size = true,
        .attachment = true,
        .origin = true,
        .clip = true,
    };

    fn isEmpty(): bool {
        return bun.bits.asInt(@This(), _) == 0;
    }

    static fn tryFromPropertyId(property_id: css.PropertyId): BackgroundProperty? {
        return (switch (property_id) {
            .@"background-color" => BackgroundProperty.@"background-color",
            .@"background-image" => BackgroundProperty.@"background-image",
            .@"background-position-x" => BackgroundProperty.@"background-position-x",
            .@"background-position-y" => BackgroundProperty.@"background-position-y",
            .@"background-position" => BackgroundProperty.@"background-position",
            .@"background-repeat" => BackgroundProperty.@"background-repeat",
            .@"background-size" => BackgroundProperty.@"background-size",
            .@"background-attachment" => BackgroundProperty.@"background-attachment",
            .@"background-origin" => BackgroundProperty.@"background-origin",
            .background => BackgroundProperty.background,
            else => null,
        });
    }
}

type ClipsAndPrefix = [css.SmallList(BackgroundClip, 1), VendorPrefix];

pub struct BackgroundHandler {
    color: CssColor? = null,
    images: css.SmallList(Image, 1)? = null,
    has_prefix: bool = false,
    x_positions: css.SmallList(HorizontalPosition, 1)? = null,
    y_positions: css.SmallList(VerticalPosition, 1)? = null,
    repeats: css.SmallList(BackgroundRepeat, 1)? = null,
    sizes: css.SmallList(BackgroundSize, 1)? = null,
    attachments: css.SmallList(BackgroundAttachment, 1)? = null,
    origins: css.SmallList(BackgroundOrigin, 1)? = null,
    clips: ClipsAndPrefix? = null,
    decls: ArrayList(Property) = undefined,
    flushed_properties: BackgroundProperty = undefined,
    has_any: bool = false,

    fn handleProperty(
        *_,
        property: *const Property,
        dest: *css.DeclarationList,
        context: *css.PropertyHandlerContext,
    ): bool {
        const allocator = context.allocator;
        switch (property.*) {
            .@"background-color" => |*val| {
                _.flushHelper(allocator, "color", CssColor, val, dest, context);
                _.color = val.deepClone(allocator);
            },
            .@"background-image" => |*val| {
                _.flushHelper(allocator, "images", SmallList(Image, 1), val, dest, context);
                _.setImages(allocator, val.deepClone(allocator), property, context);
            },
            .@"background-position" => |val| {
                let x_positions = _.initSmallListHelper(HorizontalPosition, 1, "x_positions", allocator, val.len());
                let y_positions = _.initSmallListHelper(VerticalPosition, 1, "y_positions", allocator, val.len());
                let i: usize = 0;
                while (i < val.len()) : (i += 1) {
                    x_positions[i] = val.slice()[i].x.deepClone(allocator);
                    y_positions[i] = val.slice()[i].y.deepClone(allocator);
                }
            },
            .@"background-position-x" => |val| {
                if (*x_positions := _.x_positions) x_positions.deinit(allocator);
                _.x_positions = val.deepClone(allocator);
            },
            .@"background-position-y" => |val| {
                if (*y_positions := _.y_positions) y_positions.deinit(allocator);
                _.y_positions = val.deepClone(allocator);
            },
            .@"background-repeat" => |val| {
                if (*repeats := _.repeats) repeats.deinit(allocator);
                _.repeats = val.deepClone(allocator);
            },
            .@"background-size" => |val| {
                if (*sizes := _.sizes) sizes.deinit(allocator);
                _.sizes = val.deepClone(allocator);
            },
            .@"background-attachment" => |val| {
                if (*attachments := _.attachments) attachments.deinit(allocator);
                _.attachments = val.deepClone(allocator);
            },
            .@"background-origin" => |val| {
                if (*origins := _.origins) origins.deinit(allocator);
                _.origins = val.deepClone(allocator);
            },
            .@"background-clip" => |*x| {
                const val: *const SmallList(BackgroundClip, 1) = &x.*[0];
                const vendor_prefix: VendorPrefix = x.*[1];
                if (_.clips != null) {
                    const clips_and_vp = &_.clips.?;
                    let clips: *SmallList(BackgroundClip, 1) = &clips_and_vp[0];
                    const vp: *VendorPrefix = &clips_and_vp[1];
                    if (vendor_prefix != vp.* && !val.eql(clips)) {
                        // `flush()` takes ownership of `this.clips` via `bun.take` and
                        // frees it, so `clips` (which aliases the payload of `this.clips`)
                        // is a stale pointer once `flush()` returns. Do not touch it.
                        _.flush(allocator, dest, context);
                        _.clips = .{ val.deepClone(allocator), vendor_prefix };
                    } else {
                        if (!val.eql(clips)) {
                            clips.deinit(allocator);
                            clips.* = val.deepClone(allocator);
                        }
                        bun.bits.insert(VendorPrefix, vp, vendor_prefix);
                    }
                } else {
                    _.clips = .{ val.deepClone(allocator), vendor_prefix };
                }
            },
            .background => |*val| {
                let bg_images = SmallList(Image, 1).initCapacity(allocator, val.len());
                for (*b of val.slice()) {
                    bg_images.appendAssumeCapacity(b.image.deepClone(allocator));
                }
                _.flushHelper(allocator, "images", SmallList(Image, 1), &bg_images, dest, context);
                const color = val.last().?.color.deepClone(allocator);
                _.flushHelper(allocator, "color", CssColor, &color, dest, context);
                let bg_clips = SmallList(BackgroundClip, 1).initCapacity(allocator, val.len());
                for (*b of val.slice()) {
                    bg_clips.appendAssumeCapacity(b.clip);
                }
                let clips_vp = VendorPrefix{ .none = true };
                if (_.clips != null) {
                    const clips_and_vp = &_.clips.?;
                    if (clips_vp != clips_and_vp[1] && !bg_clips.eql(&clips_and_vp[0])) {
                        _.flush(allocator, dest, context);
                    } else {
                        bun.bits.insert(VendorPrefix, &clips_vp, clips_and_vp[1]);
                    }
                }

                if (*c := _.color) c.deinit(allocator);
                _.color = color;
                _.setImages(allocator, bg_images, property, context);
                let x_positions = _.initSmallListHelper(HorizontalPosition, 1, "x_positions", allocator, val.len());
                let y_positions = _.initSmallListHelper(VerticalPosition, 1, "y_positions", allocator, val.len());
                let repeats = _.initSmallListHelper(BackgroundRepeat, 1, "repeats", allocator, val.len());
                let sizes = _.initSmallListHelper(BackgroundSize, 1, "sizes", allocator, val.len());
                let attachments = _.initSmallListHelper(BackgroundAttachment, 1, "attachments", allocator, val.len());
                let origins = _.initSmallListHelper(BackgroundOrigin, 1, "origins", allocator, val.len());

                let i: usize = 0;
                while (i < val.len()) : (i += 1) {
                    const b = &val.slice()[i];
                    x_positions[i] = b.position.x.deepClone(allocator);
                    y_positions[i] = b.position.y.deepClone(allocator);
                    repeats[i] = b.repeat.deepClone(allocator);
                    sizes[i] = b.size.deepClone(allocator);
                    attachments[i] = b.attachment.deepClone(allocator);
                    origins[i] = b.origin.deepClone(allocator);
                }

                _.clips = .{ bg_clips, clips_vp };
            },
            .unparsed => |*val| {
                if (isBackgroundProperty(val.property_id)) {
                    _.flush(allocator, dest, context);
                    let unparsed = val.deepClone(allocator);
                    context.addUnparsedFallbacksAt(&unparsed, dest.items.len);
                    if (prop := BackgroundProperty.tryFromPropertyId(val.property_id)) {
                        bun.bits.insert(BackgroundProperty, &_.flushed_properties, prop);
                    }

                    bun.handleOom(dest.append(allocator, Property{ .unparsed = unparsed }));
                } else return false;
            },
            else => return false,
        }

        _.has_any = true;
        return true;
    }

    // Either get the value from the field on `this` or initialize a new one
    fn initSmallListHelper(
        *_,
        comptime T: type,
        comptime N: comptime_int,
        comptime field: []const u8,
        allocator: Allocator,
        length: u32,
    ): []T {
        if (*list := @field(_, field)) {
            list.clearRetainingCapacity();
            list.ensureTotalCapacity(allocator, length);
            list.setLen(length);
            return list.slice_mut();
        } else {
            @field(_, field) = SmallList(T, N).initCapacity(allocator, length);
            @field(_, field).?.setLen(length);
            return @field(_, field).?.slice_mut();
        }
    }

    /// Call it after every flush of the arm: to `flush`, the last of `_.decls` is `_.images`.
    fn setImages(
        *_,
        allocator: Allocator,
        images: SmallList(Image, 1),
        property: *const Property,
        context: *css.PropertyHandlerContext,
    ) {
        // Store prefixed properties. Clear if we hit an unprefixed property and we have
        // targets. In this case, the necessary prefixes will be generated.
        _.has_prefix = images.any(struct {
            static fn predicate(item: *const Image): bool {
                return item.hasVendorPrefix();
            }
        }.predicate);
        if (_.has_prefix) {
            bun.handleOom(_.decls.append(allocator, property.deepClone(allocator)));
        } else if (context.targets.browsers != null) {
            _.decls.clearRetainingCapacity();
        }
        if (*i := _.images) i.deinit(allocator);
        _.images = images;
    }

    fn flushHelper(
        *_,
        allocator: Allocator,
        comptime field: []const u8,
        comptime T: type,
        val: *const T,
        dest: *css.DeclarationList,
        context: *css.PropertyHandlerContext,
    ) {
        if (@field(_, field) != null &&
            !@field(_, field).?.eql(val) &&
            context.targets.browsers != null && !val.isCompatible(context.targets.browsers.?))
        {
            _.flush(allocator, dest, context);
        }
    }

    inline fn push(*_, alloc: Allocator, d: *css.DeclarationList, comptime property_field_name: []const u8, val: auto) {
        bun.handleOom(d.append(alloc, @unionInit(Property, property_field_name, val)));
        const prop = @field(BackgroundProperty, property_field_name);
        bun.bits.insert(BackgroundProperty, &_.flushed_properties, prop);
    }

    fn flush(*_, allocator: Allocator, dest: *css.DeclarationList, context: *css.PropertyHandlerContext) {
        if (!_.has_any) return;
        _.has_any = false;

        // If the last declaration is prefixed, pop the last value
        // so it isn't duplicated when we flush.
        if (_.has_prefix) {
            let maybe_prop = _.decls.pop();
            if (*prop := maybe_prop) {
                prop.deinit(allocator);
            }
            _.has_prefix = false;
        }
        bun.handleOom(dest.appendSlice(allocator, _.decls.items));
        _.decls.clearRetainingCapacity();

        let maybe_color_guard = OptValDeinitWithAllocGuard<CssColor>{ val: bun.take(&_.color), alloc: allocator };
        let maybe_images_guard = OptValDeinitWithAllocGuard<css.SmallList(Image, 1)>{ val: bun.take(&_.images), alloc: allocator };
        let maybe_x_positions_guard = OptValDeinitWithAllocGuard<css.SmallList(HorizontalPosition, 1)>{ val: bun.take(&_.x_positions), alloc: allocator };
        let maybe_y_positions_guard = OptValDeinitWithAllocGuard<css.SmallList(VerticalPosition, 1)>{ val: bun.take(&_.y_positions), alloc: allocator };
        let maybe_repeats_guard = OptValDeinitWithAllocGuard<css.SmallList(BackgroundRepeat, 1)>{ val: bun.take(&_.repeats), alloc: allocator };
        let maybe_sizes_guard = OptValDeinitWithAllocGuard<css.SmallList(BackgroundSize, 1)>{ val: bun.take(&_.sizes), alloc: allocator };
        let maybe_attachments_guard = OptValDeinitWithAllocGuard<css.SmallList(BackgroundAttachment, 1)>{ val: bun.take(&_.attachments), alloc: allocator };
        let maybe_origins_guard = OptValDeinitWithAllocGuard<css.SmallList(BackgroundOrigin, 1)>{ val: bun.take(&_.origins), alloc: allocator };
        let maybe_clips_guard = ClipsDeinitGuard{ val: bun.take(&_.clips), alloc: allocator };

        if (maybe_color_guard.val != null &&
            maybe_images_guard.val != null &&
            maybe_x_positions_guard.val != null &&
            maybe_y_positions_guard.val != null &&
            maybe_repeats_guard.val != null &&
            maybe_sizes_guard.val != null &&
            maybe_attachments_guard.val != null &&
            maybe_origins_guard.val != null &&
            maybe_clips_guard.val != null)
        {
            const bg_color = &maybe_color_guard.val.?;
            let bg_images = &maybe_images_guard.val.?;
            let bg_x_positions = &maybe_x_positions_guard.val.?;
            let bg_y_positions = &maybe_y_positions_guard.val.?;
            let bg_repeats = &maybe_repeats_guard.val.?;
            let bg_sizes = &maybe_sizes_guard.val.?;
            let bg_attachments = &maybe_attachments_guard.val.?;
            let bg_origins = &maybe_origins_guard.val.?;
            let bg_clips = &maybe_clips_guard.val.?;

            // Only use shorthand syntax if the number of layers matches on all properties.
            const len = bg_images.len();
            if (bg_x_positions.len() == len &&
                bg_y_positions.len() == len &&
                bg_repeats.len() == len &&
                bg_sizes.len() == len && bg_attachments.len() == len && bg_origins.len() == len && bg_clips[0].len() == len)
            {
                const clip_prefixes = if (bg_clips.*[0].any(struct {
                    static fn predicate(clip: *const BackgroundClip): bool {
                        return clip.* == BackgroundClip.text;
                    }
                }.predicate)) context.targets.prefixes(bg_clips.*[1], .background_clip) else bg_clips.*[1];
                const clip_property = if (clip_prefixes != css.VendorPrefix{ .none = true })
                    css.Property{ .@"background-clip" = .{ bg_clips.*[0].deepClone(allocator), clip_prefixes } }
                else
                    null;

                let backgrounds = SmallList(Background, 1).initCapacity(allocator, len);
                let i: usize = 0;
                while (i < len) : (i += 1) {
                    backgrounds.appendAssumeCapacity(Background{
                        color: if (i == len - 1) bg_color.deepClone(allocator) else CssColor.default(),
                        image: bg_images.slice()[i],
                        position: BackgroundPosition{ .x = bg_x_positions.slice()[i], .y = bg_y_positions.slice()[i] },
                        repeat: bg_repeats.slice()[i],
                        size: bg_sizes.slice()[i],
                        attachment: bg_attachments.slice()[i],
                        origin: bg_origins.slice()[i],
                        clip: if (clip_prefixes == css.VendorPrefix{ .none = true }) bg_clips.*[0].slice()[i] else BackgroundClip.default(),
                    });
                }
                const _clear_guard = ClearListsGuard{
                    images: unsafe { &bg_images.* },
                    x_positions: unsafe { &bg_x_positions.* },
                    y_positions: unsafe { &bg_y_positions.* },
                    repeats: unsafe { &bg_repeats.* },
                    sizes: unsafe { &bg_sizes.* },
                    attachments: unsafe { &bg_attachments.* },
                    origins: unsafe { &bg_origins.* },
                    clips: unsafe { &bg_clips.* },
                };
                * = &_clear_guard;

                if (_.flushed_properties.isEmpty()) {
                    for (fallback of backgrounds.getFallbacks(allocator, context.targets).slice()) {
                        _.push(allocator, dest, "background", fallback);
                    }
                }

                _.push(allocator, dest, "background", backgrounds);

                if (clip := clip_property) {
                    bun.handleOom(dest.append(allocator, clip));
                    _.flushed_properties.clip = true;
                }

                _.reset(allocator);
                return;
            }
        }

        if (color_const := bun.take(&maybe_color_guard.val)) {
            let color: CssColor = color_const;
            if (!_.flushed_properties.color) {
                for (fallback of color.getFallbacks(allocator, context.targets).slice()) {
                    _.push(allocator, dest, "background-color", fallback);
                }
            }
            _.push(allocator, dest, "background-color", color);
        }

        if (images_ := bun.take(&maybe_images_guard.val)) {
            let images: css.SmallList(Image, 1) = images_;
            if (!_.flushed_properties.image) {
                let fallbacks = images.getFallbacks(allocator, context.targets);
                for (fallback of fallbacks.slice()) {
                    _.push(allocator, dest, "background-image", fallback);
                }
            }
            _.push(allocator, dest, "background-image", images);
        }

        if (maybe_x_positions_guard.val != null && maybe_y_positions_guard.val != null && maybe_x_positions_guard.val.?.len() == maybe_y_positions_guard.val.?.len()) {
            let positions = SmallList(BackgroundPosition, 1).initCapacity(allocator, maybe_x_positions_guard.val.?.len());
            let i: usize = 0;
            const x_slice = maybe_x_positions_guard.val.?.slice();
            const y_slice = maybe_y_positions_guard.val.?.slice();
            while (i < maybe_x_positions_guard.val.?.len()) : (i += 1) {
                positions.appendAssumeCapacity(BackgroundPosition{ .x = x_slice[i], .y = y_slice[i] });
            }
            maybe_x_positions_guard.val.?.clearRetainingCapacity();
            maybe_y_positions_guard.val.?.clearRetainingCapacity();
            _.push(allocator, dest, "background-position", positions);
        } else {
            if (x := bun.take(&maybe_x_positions_guard.val)) {
                _.push(allocator, dest, "background-position-x", x);
            }
            if (y := bun.take(&maybe_y_positions_guard.val)) {
                _.push(allocator, dest, "background-position-y", y);
            }
        }

        if (rep := bun.take(&maybe_repeats_guard.val)) {
            _.push(allocator, dest, "background-repeat", rep);
        }

        if (rep := bun.take(&maybe_sizes_guard.val)) {
            _.push(allocator, dest, "background-size", rep);
        }

        if (rep := bun.take(&maybe_attachments_guard.val)) {
            _.push(allocator, dest, "background-attachment", rep);
        }

        if (rep := bun.take(&maybe_origins_guard.val)) {
            _.push(allocator, dest, "background-origin", rep);
        }

        if (c := bun.take(&maybe_clips_guard.val)) {
            const bg_clips = c[0];
            const vp = c[1];
            const prefixes = if (bg_clips.any(struct {
                static fn predicate(clip: *const BackgroundClip): bool {
                    return clip.* == BackgroundClip.text;
                }
            }.predicate)) context.targets.prefixes(vp, css.prefixes.Feature.background_clip) else vp;
            dest.append(
                allocator,
                Property{
                    .@"background-clip" = .{ bg_clips.deepClone(allocator), prefixes },
                },
            ) catch e => bun.handleOom(e);
            _.flushed_properties.clip = true;
        }

        _.reset(allocator);
    }

    fn reset(*_, allocator: Allocator) {
        if (c := _.color) c.deinit(allocator);
        _.color = null;
        if (*i := _.images) i.deinit(allocator);
        _.images = null;
        if (*x := _.x_positions) x.deinit(allocator);
        _.x_positions = null;
        if (*y := _.y_positions) y.deinit(allocator);
        _.y_positions = null;
        if (*r := _.repeats) r.deinit(allocator);
        _.repeats = null;
        if (*s := _.sizes) s.deinit(allocator);
        _.sizes = null;
        if (*a := _.attachments) a.deinit(allocator);
        _.attachments = null;
        if (*o := _.origins) o.deinit(allocator);
        _.origins = null;
        if (_.clips != null) {
            const c = &_.clips.?;
            c[0].deinit(allocator);
        }
        _.clips = null;
    }

    fn finalize(*_, dest: *css.DeclarationList, context: *css.PropertyHandlerContext) {
        const allocator = context.allocator;
        _.flush(allocator, dest, context);
        _.flushed_properties = BackgroundProperty{};
    }
}

fn isBackgroundProperty(property_id: css.PropertyId): bool {
    return switch (property_id) {
        .@"background-color",
        .@"background-image",
        .@"background-position",
        .@"background-position-x",
        .@"background-position-y",
        .@"background-repeat",
        .@"background-size",
        .@"background-attachment",
        .@"background-origin",
        .@"background-clip",
        .background => true,
        else => false,
    };
}

import bun from "bun";

fn ArrayList(comptime T: type): type {
    return std.array_list.Aligned(T, null);
}
const Allocator = std.mem.Allocator;
