// SPDX-License-Identifier: GPL-3.0-or-later
{
    static const YR_PipelineV1 pipeline{sizeof(YR_PipelineV1),1,
        [](int32_t domain,const YR_PlanInputV1* input)->int32_t {
            if (domain!=YR_PLAN_ROUTES || (selection!=52001 && selection!=52002)) return 0;
            if (!input->visit(input->context,"P5Data",const_cast<YR_PlanInputV1*>(input),
                [](void* raw,const char*,const char* value)->int32_t {
                    const auto* host=static_cast<const YR_PlanInputV1*>(raw);
                    const YR_PlanItemV1 route{YR_PLAN_ROUTE,0,0,0,0,0,value};
                    return host->emit(host->context,&route);
                })) return 0;
            if (selection==52002) {
                const YR_PlanItemV1 bad{YR_PLAN_MEMBER,9,0,0,0,0,"missing"};
                input->emit(input->context,&bad);
            }
            return 1;
        },
        [](int32_t domain,const YR_PlanItemV1*,uint32_t,int32_t* out)->int32_t {
            if (selection!=52001 || domain!=YR_PLAN_RALLY) return 0;
            *out=1;
            return 1;
        }};
    if (s->publish(s->context,YR_B2_PIPELINE_SERVICE,1,&pipeline,sizeof(pipeline))) return 1;
}
