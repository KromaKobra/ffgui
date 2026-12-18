.pragma library

// Literal drawtext input passes through the graph and then the option parser.
function literal(text) {
    return text.replace(/[\\':]/g, "\\$&").replace(/[\\'\[\],;]/g, "\\$&")
}

function graph(state, extra) {
    const filters = state.steps.map(step => step.filter)
    if (extra) filters.push(extra.filter)
    if (state.brightness !== 0 || state.contrast !== 1 || state.gamma !== 1 || state.saturation !== 1)
        filters.push("eq=brightness=" + state.brightness + ":contrast=" + state.contrast
                     + ":gamma=" + state.gamma + ":saturation=" + state.saturation)
    if (state.grayscale || state.hue)
        filters.push(state.grayscale ? "hue=s=0" : "hue=h=" + state.hue)
    if (state.text.length) {
        const x = "(w-text_w)*" + state.textX / 100
        const y = "(h-text_h)*" + state.textY / 100
        filters.push("drawtext=expansion=none:text=" + literal(state.text)
                     + ":fontsize=" + state.fontSize + ":fontcolor=" + state.ink
                     + ":borderw=1:bordercolor=black@0.5:x=" + x + ":y=" + y)
    }
    return filters.join(",")
}
