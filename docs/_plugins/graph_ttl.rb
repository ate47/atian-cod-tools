# frozen_string_literal: true

require 'json/ld'
require 'rdf/turtle'

# Parses the generated graph.jsonld as JSON-LD (the build fails if it is invalid) and writes the same
# graph as Turtle in graph.ttl.

Jekyll::Hooks.register :site, :post_write do |site|
  source = File.join(site.dest, 'graph.jsonld')
  next unless File.exist?(source)

  begin
    graph = RDF::Graph.new
    JSON::LD::Reader.open(source, validate: true) { |reader| graph << reader }
    prefixes = {
      schema: 'https://schema.org/',
      dct: 'http://purl.org/dc/terms/',
      dcat: 'http://www.w3.org/ns/dcat#'
    }
    RDF::Turtle::Writer.open(File.join(site.dest, 'graph.ttl'), prefixes: prefixes) { |writer| writer << graph }
    Jekyll.logger.info 'Graph:', "#{graph.count} triples"
  rescue StandardError => e
    raise Jekyll::Errors::FatalException, "Invalid graph.jsonld: #{e.message}"
  end
end
