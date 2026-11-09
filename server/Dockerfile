FROM public.ecr.aws/docker/library/golang:1.24-alpine AS build
WORKDIR /src
COPY go.mod ./
COPY cmd ./cmd
COPY internal ./internal
RUN CGO_ENABLED=0 GOOS=linux go build -trimpath -ldflags="-s -w" -o /out/kide-api ./cmd/kide-api

FROM public.ecr.aws/docker/library/alpine:3.22
RUN addgroup -g 10001 -S kide && adduser -u 10001 -S -D -H -G kide kide
COPY --from=build /out/kide-api /usr/local/bin/kide-api
USER 10001:10001
EXPOSE 8080
HEALTHCHECK --interval=20s --timeout=3s --retries=3 CMD wget -q -O /dev/null http://127.0.0.1:8080/healthz || exit 1
ENTRYPOINT ["/usr/local/bin/kide-api"]
