.pragma library

function graph(state, extra) {
    const filters = state.steps.map(step => step.filter)
    if (extra) filters.push(extra.filter)
    if (state.brightness !== 0 || state.contrast !== 1 || state.gamma !== 1 || state.saturation !== 1)
        filters.push("eq=brightness=" + state.brightness + ":contrast=" + state.contrast
                     + ":gamma=" + state.gamma + ":saturation=" + state.saturation)
    if (state.grayscale || state.hue)
        filters.push(state.grayscale ? "hue=s=0" : "hue=h=" + state.hue)
    return filters.join(",")
}
