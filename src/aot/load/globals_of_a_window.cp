// Source: bun-v1.5.0 src/aot/load/globals_of_a_window.rs | Eco: standalone

import table from "../builtins/table.cp";

pub const NAMES = [
    "DOMException", "EventTarget", "NamedNodeMap", "Node", "Attr", "Element", "DocumentFragment", "DOMImplementation",
    "Document", "XMLDocument", "CharacterData", "Text", "CDATASection", "ProcessingInstruction", "Comment",
    "DocumentType", "NodeList", "RadioNodeList", "HTMLCollection", "HTMLOptionsCollection", "DOMStringMap",
    "DOMTokenList", "StyleSheetList", "HTMLElement", "HTMLHeadElement", "HTMLTitleElement", "HTMLBaseElement",
    "HTMLLinkElement", "HTMLMetaElement", "HTMLStyleElement", "HTMLBodyElement", "HTMLHeadingElement",
    "HTMLParagraphElement", "HTMLHRElement", "HTMLPreElement", "HTMLUListElement", "HTMLOListElement",
    "HTMLLIElement", "HTMLMenuElement", "HTMLDListElement", "HTMLDivElement", "HTMLAnchorElement", "HTMLAreaElement",
    "HTMLBRElement", "HTMLButtonElement", "HTMLCanvasElement", "HTMLDataElement", "HTMLDataListElement",
    "HTMLDetailsElement", "HTMLDialogElement", "HTMLDirectoryElement", "HTMLFieldSetElement", "HTMLFontElement",
    "HTMLFormElement", "HTMLHtmlElement", "HTMLImageElement", "HTMLInputElement", "HTMLLabelElement",
    "HTMLLegendElement", "HTMLMapElement", "HTMLMarqueeElement", "HTMLMediaElement", "HTMLMeterElement",
    "HTMLModElement", "HTMLOptGroupElement", "HTMLOptionElement", "HTMLOutputElement", "HTMLPictureElement",
    "HTMLProgressElement", "HTMLQuoteElement", "HTMLScriptElement", "HTMLSelectElement", "HTMLSlotElement",
    "HTMLSourceElement", "HTMLSpanElement", "HTMLTableCaptionElement", "HTMLTableCellElement", "HTMLTableColElement",
    "HTMLTableElement", "HTMLTimeElement", "HTMLTableRowElement", "HTMLTableSectionElement", "HTMLTemplateElement",
    "HTMLTextAreaElement", "HTMLUnknownElement", "HTMLFrameElement", "HTMLFrameSetElement", "HTMLIFrameElement",
    "HTMLEmbedElement", "HTMLObjectElement", "HTMLParamElement", "HTMLVideoElement", "HTMLAudioElement",
    "HTMLTrackElement", "HTMLFormControlsCollection", "SVGElement", "SVGGraphicsElement", "SVGSVGElement",
    "SVGTitleElement", "SVGAnimatedString", "SVGNumber", "SVGStringList", "Event", "CloseEvent", "CustomEvent",
    "MessageEvent", "ErrorEvent", "HashChangeEvent", "PopStateEvent", "StorageEvent", "ProgressEvent",
    "PageTransitionEvent", "SubmitEvent", "UIEvent", "FocusEvent", "InputEvent", "MouseEvent", "KeyboardEvent",
    "TouchEvent", "CompositionEvent", "WheelEvent", "BarProp", "External", "Location", "History", "Screen", "Crypto",
    "Performance", "Navigator", "PluginArray", "MimeTypeArray", "Plugin", "MimeType", "FileReader", "FormData",
    "Blob", "File", "FileList", "ValidityState", "DOMParser", "XMLSerializer", "XMLHttpRequestEventTarget",
    "XMLHttpRequestUpload", "XMLHttpRequest", "WebSocket", "NodeFilter", "NodeIterator", "TreeWalker",
    "AbstractRange", "Range", "StaticRange", "Selection", "Storage", "CustomElementRegistry", "ShadowRoot",
    "MutationObserver", "MutationRecord", "Uint8Array", "Uint16Array", "Uint32Array", "Uint8ClampedArray",
    "Int8Array", "Int16Array", "Int32Array", "Float32Array", "Float64Array", "ArrayBuffer", "DOMRectReadOnly",
    "DOMRect", "Image", "Audio", "Option", "CSS", "addEventListener", "alert", "blur", "cancelAnimationFrame",
    "close", "confirm", "createPopup", "dispatchEvent", "document", "focus", "frames", "getComputedStyle", "history",
    "innerHeight", "innerWidth", "length", "localStorage", "location", "matchMedia", "moveBy", "moveTo", "name",
    "navigator", "open", "outerHeight", "outerWidth", "pageXOffset", "pageYOffset", "parent", "postMessage", "print",
    "prompt", "removeEventListener", "requestAnimationFrame", "resizeBy", "resizeTo", "screen", "screenLeft",
    "screenTop", "screenX", "screenY", "scroll", "scrollBy", "scrollLeft", "scrollTo", "scrollTop", "scrollX",
    "scrollY", "self", "sessionStorage", "stop", "top", "Window", "window", "reportError", "jsdom", "Request", "URL",
    "onerror", "onmessage", "Response", "MessagePort", "fetch", "Headers", "AbortController", "AbortSignal",
    "URLSearchParams",
];

fn dedup_sorted_u32(list: *std.array_list.Managed(u32)) {
    if (list.items.len <= 1) return;
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        if (list.items[read] != list.items[write - 1]) {
            list.items[write] = list.items[read];
            write += 1;
        }
    }
    list.items.len = write;
}

pub fn globals_that_a_window_replaces(allocator: std.mem.Allocator): std.array_list.Managed(u32)! {
    let globals = std.array_list.Managed(u32).init(allocator);
    errdefer globals.deinit();
    for (entry_name of NAMES) {
        if (name_id := table.find_name(entry_name)) {
            if (global_id := table.global(name_id)) {
                globals.append(u32(@intFromEnum(global_id)))?;
            }
        }
    }
    const sort_ctx: void = undefined;
    std.mem.sort(u32, globals.items, sort_ctx, std.sort.asc(u32));
    dedup_sorted_u32(*globals);
    return globals;
}
