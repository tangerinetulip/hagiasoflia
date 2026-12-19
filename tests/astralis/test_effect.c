/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <astralis/effect.h>
static int eq(struct ast_rgb a, struct ast_rgb b) { return a.r==b.r && a.g==b.g && a.b==b.b; }
static int sum(struct ast_rgb a) { return a.r+a.g+a.b; }
int main(void) {
    unsigned n=AST_DECAY_MS;
    struct ast_rgb left=ast_render(0,0,1,0,0,n,100);
    struct ast_rgb right=ast_render(1,0,1,0,0,n,100);
    assert(left.r==71 && left.g==49 && left.b==0);
    assert(right.r==17 && right.g==28 && right.b==20);
    assert(eq(left,ast_render(0,0,1,0,30000,n,100)));
    assert(ast_render(0,0,1,0,15000,n,100).r==31);
    assert(ast_render(1,0,1,0,15000,n,100).g==66);
    for (unsigned side=0;side<2;side++) {
        for (unsigned swap=0;swap<2;swap++) {
            struct ast_rgb thumb=ast_render(side,1,1,swap,0,n,100);
            assert(side?thumb.b==0:thumb.g>thumb.r);
            for (unsigned phase=0;phase<30000;phase+=125) {
                assert(eq(thumb,ast_render(side,1,1,swap,phase,n,100)));
                for(unsigned zone=0;zone<2;zone++) {
                    struct ast_rgb base=ast_render(side,zone,1,swap,phase,n,100);
                    struct ast_rgb first=ast_render(side,zone,1,swap,phase,0,100);
                    assert(sum(first)>sum(base));
                    for(unsigned age=0;age<700;age+=50) {
                        struct ast_rgb a=ast_render(side,zone,1,swap,phase,age,100);
                        struct ast_rgb b=ast_render(side,zone,1,swap,phase,age+50,100);
                        assert(a.r>=b.r && a.g>=b.g && a.b>=b.b);
                        assert(a.r<=115 && a.g<=115 && a.b<=115);
                    }
                    assert(eq(base,ast_render(side,zone,1,swap,phase,701,100)));
                    assert(eq(ast_render(side,zone,1,swap,phase,0,0),(struct ast_rgb){0}));
                }
            }
        }
    }
    assert(eq(ast_render(0,0,1,1,0,n,100),ast_render(1,0,1,1,15000,n,100)));
    assert(eq(ast_render(1,0,1,1,0,n,100),ast_render(0,0,1,1,15000,n,100)));
    assert(eq(ast_render(0,0,0,1,0,n,100),ast_render(0,0,0,1,15000,n,100)));
    puts("PASS: palette, half-cycle, fixed thumbs, persistence monotonicity, ceiling, static mode, hue exchange, brightness scaling");
}
