declare module "astro:actions" {
	type Actions = typeof import("/data/dev/bun/test/js/third_party/astro/fixtures/src/actions")["server"];

	export const actions: Actions;
}